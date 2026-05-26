#include "fs.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

typedef struct {
    char **patterns;
    size_t count;
    int loaded;
} IgnoreRules;

static IgnoreRules g_ignore_rules = {0};

static int list_reserve(PathList *list, size_t needed) {
    if (needed <= list->capacity) {
        return 0;
    }

    size_t new_capacity = list->capacity == 0 ? 32 : list->capacity * 2;
    while (new_capacity < needed) {
        new_capacity *= 2;
    }

    char **grown = realloc(list->items, new_capacity * sizeof(char *));
    if (grown == NULL) {
        return -1;
    }

    list->items = grown;
    list->capacity = new_capacity;
    return 0;
}

void path_list_init(PathList *list) {
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

void path_list_free(PathList *list) {
    size_t i;
    for (i = 0; i < list->count; ++i) {
        free(list->items[i]);
    }
    free(list->items);
    path_list_init(list);
}

int path_list_contains(const PathList *list, const char *path) {
    size_t i;
    for (i = 0; i < list->count; ++i) {
        if (strcmp(list->items[i], path) == 0) {
            return 1;
        }
    }
    return 0;
}

int path_list_push_unique(PathList *list, const char *path) {
    if (path_list_contains(list, path)) {
        return 0;
    }

    if (list_reserve(list, list->count + 1) != 0) {
        return -1;
    }

    list->items[list->count] = strdup(path);
    if (list->items[list->count] == NULL) {
        return -1;
    }
    list->count += 1;
    return 0;
}

static int is_skip_name(const char *name) {
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strcmp(name, ".minit") == 0;
}

static const char *normalize_path(const char *path) {
    while (path[0] == '.' && path[1] == '/') {
        path += 2;
    }
    if (path[0] == '\0') {
        return ".";
    }
    return path;
}

static int ends_with(const char *value, const char *suffix) {
    size_t vlen = strlen(value);
    size_t slen = strlen(suffix);
    if (slen > vlen) {
        return 0;
    }
    return strcmp(value + vlen - slen, suffix) == 0;
}

static int ignore_add_pattern(const char *line) {
    if (g_ignore_rules.count == 0) {
        g_ignore_rules.patterns = malloc(16 * sizeof(char *));
        if (g_ignore_rules.patterns == NULL) {
            return -1;
        }
    } else if (g_ignore_rules.count % 16 == 0) {
        size_t next_capacity = g_ignore_rules.count + 16;
        char **grown = realloc(g_ignore_rules.patterns, next_capacity * sizeof(char *));
        if (grown == NULL) {
            return -1;
        }
        g_ignore_rules.patterns = grown;
    }

    g_ignore_rules.patterns[g_ignore_rules.count] = strdup(line);
    if (g_ignore_rules.patterns[g_ignore_rules.count] == NULL) {
        return -1;
    }
    g_ignore_rules.count += 1;
    return 0;
}

static void load_ignore_rules(void) {
    FILE *fp;
    char line[1024];

    if (g_ignore_rules.loaded) {
        return;
    }
    g_ignore_rules.loaded = 1;

    fp = fopen(".minitignore", "r");
    if (fp == NULL) {
        return;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' ' || line[len - 1] == '\t')) {
            line[--len] = '\0';
        }
        while (line[0] == ' ' || line[0] == '\t') {
            memmove(line, line + 1, strlen(line));
            len = strlen(line);
        }
        if (len == 0 || line[0] == '#') {
            continue;
        }
        if (ignore_add_pattern(line) != 0) {
            break;
        }
    }

    fclose(fp);
}

int path_is_ignored(const char *path) {
    size_t i;
    const char *normalized = normalize_path(path);
    const char *base = strrchr(normalized, '/');
    base = base == NULL ? normalized : base + 1;

    if (strcmp(normalized, ".minitignore") == 0) {
        return 0;
    }
    if (strcmp(normalized, ".minit") == 0 || strncmp(normalized, ".minit/", 7) == 0) {
        return 1;
    }

    load_ignore_rules();

    for (i = 0; i < g_ignore_rules.count; ++i) {
        const char *pattern = g_ignore_rules.patterns[i];
        size_t plen = strlen(pattern);
        if (plen == 0) {
            continue;
        }

        if (pattern[plen - 1] == '/') {
            char dir_pattern[1024];
            size_t dir_len = plen - 1;
            if (dir_len >= sizeof(dir_pattern)) {
                continue;
            }
            memcpy(dir_pattern, pattern, dir_len);
            dir_pattern[dir_len] = '\0';

            if (strcmp(normalized, dir_pattern) == 0) {
                return 1;
            }
            if (strncmp(normalized, dir_pattern, dir_len) == 0 && normalized[dir_len] == '/') {
                return 1;
            }
            continue;
        }

        if (pattern[0] == '*') {
            if (ends_with(normalized, pattern + 1) || ends_with(base, pattern + 1)) {
                return 1;
            }
            continue;
        }

        if (strcmp(normalized, pattern) == 0 || strcmp(base, pattern) == 0) {
            return 1;
        }
    }

    return 0;
}

#if defined(MINIT_TEST_BUILD)
void test_reset_ignore_rules(void) {
    g_ignore_rules.loaded = 0;
}
#endif

static int collect_recursive(const char *path, PathList *out) {
    struct stat st;
    if (lstat(path, &st) != 0) {
        return -1;
    }

    if (S_ISREG(st.st_mode)) {
        const char *normalized = normalize_path(path);
        if (path_is_ignored(normalized)) {
            return 0;
        }
        return path_list_push_unique(out, normalized);
    }

    if (!S_ISDIR(st.st_mode)) {
        return 0;
    }

    if (path_is_ignored(path)) {
        return 0;
    }

    DIR *dir = opendir(path);
    if (dir == NULL) {
        return -1;
    }

    for (;;) {
        struct dirent *entry = readdir(dir);
        if (entry == NULL) {
            break;
        }

        if (is_skip_name(entry->d_name)) {
            continue;
        }

        char child[PATH_MAX];
        if (snprintf(child, sizeof(child), "%s/%s", path, entry->d_name) >= (int) sizeof(child)) {
            closedir(dir);
            return -1;
        }

        if (collect_recursive(child, out) != 0) {
            closedir(dir);
            return -1;
        }
    }

    closedir(dir);
    return 0;
}

int collect_files(const char *input_path, PathList *out) {
    if (strcmp(input_path, ".") == 0) {
        return collect_recursive(".", out);
    }
    return collect_recursive(input_path, out);
}

unsigned long long file_size_bytes(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        return 0;
    }
    return (unsigned long long) st.st_size;
}

unsigned long long file_mtime_seconds(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        return 0;
    }
    return (unsigned long long) st.st_mtime;
}

unsigned long long file_hash_fnv1a(const char *path) {
    FILE *fp = fopen(path, "rb");
    unsigned long long hash = 1469598103934665603ULL;
    unsigned char buffer[4096];

    if (fp == NULL) {
        return 0;
    }

    for (;;) {
        size_t n = fread(buffer, 1, sizeof(buffer), fp);
        size_t i;
        if (n == 0) {
            break;
        }
        for (i = 0; i < n; ++i) {
            hash ^= (unsigned long long) buffer[i];
            hash *= 1099511628211ULL;
        }
    }

    fclose(fp);
    return hash;
}
