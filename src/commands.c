#include "commands.h"

#include "fs.h"
#include "index.h"
#include "object_store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define C_RESET "\x1b[0m"
#define C_BOLD "\x1b[1m"
#define C_GREEN "\x1b[32m"
#define C_YELLOW "\x1b[33m"
#define C_RED "\x1b[31m"
#define C_CYAN "\x1b[36m"

static int minit_exists(void) {
    struct stat st;
    return stat(MINIT_DIR, &st) == 0 && S_ISDIR(st.st_mode);
}

static int read_head(char *buffer, size_t buffer_size) {
    FILE *fp = fopen(".minit/HEAD", "r");
    size_t n;
    if (fp == NULL) {
        buffer[0] = '\0';
        return 0;
    }
    n = fread(buffer, 1, buffer_size - 1, fp);
    buffer[n] = '\0';
    fclose(fp);
    while (n > 0 && (buffer[n - 1] == '\n' || buffer[n - 1] == '\r')) {
        buffer[--n] = '\0';
    }
    return 0;
}

static int path_in_scope(const char *path, const char *scope) {
    size_t n;
    if (strcmp(scope, ".") == 0) {
        return 1;
    }
    if (strcmp(path, scope) == 0) {
        return 1;
    }
    n = strlen(scope);
    return strncmp(path, scope, n) == 0 && path[n] == '/';
}

int cmd_init(void) {
    if (minit_exists()) {
        printf("Repository already initialized in .minit\n");
        return 0;
    }

    if (mkdir(MINIT_DIR, 0755) != 0) {
        perror("mkdir .minit");
        return 1;
    }
    if (mkdir(".minit/commits", 0755) != 0) {
        perror("mkdir .minit/commits");
        return 1;
    }
    if (object_store_init() != 0) {
        fprintf(stderr, "Failed to initialize object store\n");
        return 1;
    }

    Index index;
    index_init(&index);
    if (index_save(&index) != 0) {
        index_free(&index);
        fprintf(stderr, "Failed to initialize index\n");
        return 1;
    }
    index_free(&index);

    {
        FILE *head = fopen(".minit/HEAD", "w");
        if (head == NULL) {
            fprintf(stderr, "Failed to initialize HEAD\n");
            return 1;
        }
        fclose(head);
    }

    printf("Initialized empty minit repository in .minit\n");
    return 0;
}

int cmd_add(int argc, char **argv) {
    if (!minit_exists()) {
        fprintf(stderr, "Not a minit repository. Run `minit init` first.\n");
        return 1;
    }

    if (argc < 1) {
        fprintf(stderr, "Usage: minit add <path...>\n");
        return 1;
    }

    Index index;
    size_t added = 0;
    size_t unchanged = 0;
    size_t removed = 0;
    int had_pathspec_error = 0;
    int i;
    index_init(&index);

    if (index_load(&index) != 0) {
        fprintf(stderr, "Failed to load index\n");
        index_free(&index);
        return 1;
    }

    for (i = 0; i < argc; ++i) {
        PathList paths;
        size_t j;
        size_t k;
        struct stat arg_st;
        path_list_init(&paths);

        if (lstat(argv[i], &arg_st) != 0) {
            int removed_here = index_remove(&index, argv[i]);
            if (removed_here > 0) {
                removed += (size_t) removed_here;
            } else {
                fprintf(stderr, "pathspec '%s' did not match any files\n", argv[i]);
                had_pathspec_error = 1;
            }
            continue;
        }

        if (!S_ISREG(arg_st.st_mode) && !S_ISDIR(arg_st.st_mode)) {
            fprintf(stderr, "pathspec '%s' is not a regular file or directory\n", argv[i]);
            had_pathspec_error = 1;
            continue;
        }

        if (collect_files(argv[i], &paths) != 0) {
            fprintf(stderr, "Unable to add path: %s\n", argv[i]);
            had_pathspec_error = 1;
            path_list_free(&paths);
            continue;
        }

        for (j = 0; j < paths.count; ++j) {
            unsigned long long size = file_size_bytes(paths.items[j]);
            unsigned long long mtime = file_mtime_seconds(paths.items[j]);
            unsigned long long hash = file_hash_fnv1a(paths.items[j]);
            char blob_oid[41];
            const IndexEntry *existing;

            if (object_store_write_blob_from_file(paths.items[j], blob_oid) != 0) {
                fprintf(stderr, "Failed to write blob object for: %s\n", paths.items[j]);
                path_list_free(&paths);
                index_free(&index);
                return 1;
            }

            existing = index_find(&index, paths.items[j]);
            if (existing != NULL &&
                strcmp(existing->blob_oid, blob_oid) == 0 &&
                existing->size == size &&
                existing->hash == hash) {
                unchanged += 1;
                continue;
            }

            if (index_upsert(&index, paths.items[j], size, mtime, hash, blob_oid) != 0) {
                fprintf(stderr, "Failed to stage file: %s\n", paths.items[j]);
                path_list_free(&paths);
                index_free(&index);
                return 1;
            }
            added += 1;
        }

        for (k = index.count; k > 0; --k) {
            const IndexEntry *entry = &index.entries[k - 1];
            if (!path_in_scope(entry->path, argv[i])) {
                continue;
            }
            if (path_list_contains(&paths, entry->path)) {
                continue;
            }
            if (index_remove(&index, entry->path) > 0) {
                removed += 1;
            }
        }

        path_list_free(&paths);
    }

    if (index_save(&index) != 0) {
        fprintf(stderr, "Failed to save index\n");
        index_free(&index);
        return 1;
    }

    index_free(&index);
    if (added == 0) {
        printf("No changes added to staging area");
        if (unchanged > 0 || removed > 0) {
            printf(" (");
            if (unchanged > 0) {
                printf("%zu unchanged", unchanged);
            }
            if (unchanged > 0 && removed > 0) {
                printf(", ");
            }
            if (removed > 0) {
                printf("%zu deletion(s) staged", removed);
            }
            printf(")\n");
        } else {
            printf("\n");
        }
    } else {
        printf("Staged %zu file(s)", added);
        if (unchanged > 0) {
            printf(" (%zu unchanged skipped)", unchanged);
        }
        if (removed > 0) {
            printf(" (%zu deletion(s) staged)", removed);
        }
        printf("\n");
    }
    return had_pathspec_error ? 1 : 0;
}

int cmd_status(void) {
    if (!minit_exists()) {
        fprintf(stderr, "Not a minit repository. Run `minit init` first.\n");
        return 1;
    }

    Index index;
    PathList working_files;
    size_t i;
    int has_changes = 0;

    index_init(&index);
    path_list_init(&working_files);

    if (index_load(&index) != 0) {
        fprintf(stderr, "Failed to load index\n");
        return 1;
    }

    if (collect_files(".", &working_files) != 0) {
        fprintf(stderr, "Failed to scan working tree\n");
        index_free(&index);
        path_list_free(&working_files);
        return 1;
    }

    printf(C_BOLD C_YELLOW "Modified files:" C_RESET "\n");
    for (i = 0; i < index.count; ++i) {
        const IndexEntry *entry = &index.entries[i];
        if (access(entry->path, F_OK) != 0) {
            continue;
        }
        {
            unsigned long long hash = file_hash_fnv1a(entry->path);
            if (hash != entry->hash) {
                printf(C_YELLOW "  M %s" C_RESET "\n", entry->path);
                has_changes = 1;
            }
        }
    }

    printf(C_BOLD C_RED "Deleted files:" C_RESET "\n");
    for (i = 0; i < index.count; ++i) {
        const IndexEntry *entry = &index.entries[i];
        if (access(entry->path, F_OK) != 0) {
            printf(C_RED "  D %s" C_RESET "\n", entry->path);
            has_changes = 1;
        }
    }

    printf(C_BOLD C_CYAN "Untracked files:" C_RESET "\n");
    for (i = 0; i < working_files.count; ++i) {
        if (index_find(&index, working_files.items[i]) == NULL) {
            printf(C_CYAN "  ?? %s" C_RESET "\n", working_files.items[i]);
            has_changes = 1;
        }
    }

    if (!has_changes) {
        printf(C_GREEN "Working tree clean" C_RESET "\n");
    }

    index_free(&index);
    path_list_free(&working_files);
    return 0;
}

int cmd_commit(int argc, char **argv) {
    Index index;
    const char *message = NULL;
    int i;
    char parent[128];
    char tree_oid[41];
    char commit_oid[41];
    char *tree_payload;
    size_t tree_cap = 1024;
    size_t tree_len = 0;
    char *commit_payload;
    size_t commit_cap;
    size_t commit_len;
    time_t now;
    FILE *fp;

    if (!minit_exists()) {
        fprintf(stderr, "Not a minit repository. Run `minit init` first.\n");
        return 1;
    }

    for (i = 0; i < argc; ++i) {
        if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            message = argv[i + 1];
            i += 1;
            continue;
        }
    }

    if (message == NULL || message[0] == '\0') {
        fprintf(stderr, "Usage: minit commit -m <message>\n");
        return 1;
    }

    index_init(&index);
    if (index_load(&index) != 0) {
        fprintf(stderr, "Failed to load index. Stage files with `minit add` first.\n");
        index_free(&index);
        return 1;
    }

    if (index.count == 0) {
        fprintf(stderr, "Nothing to commit (empty index).\n");
        index_free(&index);
        return 1;
    }

    if (mkdir(".minit/commits", 0755) != 0 && access(".minit/commits", F_OK) != 0) {
        perror("mkdir .minit/commits");
        index_free(&index);
        return 1;
    }

    tree_payload = malloc(tree_cap);
    if (tree_payload == NULL) {
        index_free(&index);
        return 1;
    }

    for (i = 0; i < (int) index.count; ++i) {
        int needed = snprintf(NULL, 0, "100644 blob %s\t%s\n", index.entries[i].blob_oid, index.entries[i].path);
        if (tree_len + (size_t) needed + 1 > tree_cap) {
            size_t next_cap = tree_cap * 2;
            while (tree_len + (size_t) needed + 1 > next_cap) {
                next_cap *= 2;
            }
            char *grown = realloc(tree_payload, next_cap);
            if (grown == NULL) {
                free(tree_payload);
                index_free(&index);
                return 1;
            }
            tree_payload = grown;
            tree_cap = next_cap;
        }
        tree_len += (size_t) snprintf(tree_payload + tree_len, tree_cap - tree_len, "100644 blob %s\t%s\n",
                                      index.entries[i].blob_oid, index.entries[i].path);
    }
    if (object_store_write_tree(tree_payload, tree_len, tree_oid) != 0) {
        fprintf(stderr, "Failed to write tree object\n");
        free(tree_payload);
        index_free(&index);
        return 1;
    }
    free(tree_payload);

    read_head(parent, sizeof(parent));
    now = time(NULL);

    commit_cap = 2048 + strlen(message);
    commit_payload = malloc(commit_cap);
    if (commit_payload == NULL) {
        index_free(&index);
        return 1;
    }
    commit_len = 0;
    commit_len += (size_t) snprintf(commit_payload + commit_len, commit_cap - commit_len, "tree %s\n", tree_oid);
    if (parent[0] != '\0') {
        commit_len += (size_t) snprintf(commit_payload + commit_len, commit_cap - commit_len, "parent %s\n", parent);
    }
    commit_len += (size_t) snprintf(commit_payload + commit_len, commit_cap - commit_len, "author minit %lld +0000\n",
                                    (long long) now);
    commit_len += (size_t) snprintf(commit_payload + commit_len, commit_cap - commit_len, "committer minit %lld +0000\n\n",
                                    (long long) now);
    commit_len += (size_t) snprintf(commit_payload + commit_len, commit_cap - commit_len, "%s\n", message);

    if (object_store_write_commit(commit_payload, commit_len, commit_oid) != 0) {
        fprintf(stderr, "Failed to write commit object\n");
        free(commit_payload);
        index_free(&index);
        return 1;
    }
    free(commit_payload);

    fp = fopen(".minit/HEAD", "w");
    if (fp == NULL) {
        fprintf(stderr, "Failed to update HEAD\n");
        index_free(&index);
        return 1;
    }
    fprintf(fp, "%s\n", commit_oid);
    fclose(fp);

    {
        FILE *log = fopen(".minit/commits.log", "a");
        if (log != NULL) {
            fprintf(log, "%s %s\n", commit_oid, message);
            fclose(log);
        }
    }

    printf("[%s] %s\n", commit_oid, message);
    printf("%zu file(s) committed\n", index.count);
    index_free(&index);
    return 0;
}

int cmd_log(void) {
    char current[128];
    int commit_count = 0;

    if (!minit_exists()) {
        fprintf(stderr, "Not a minit repository. Run `minit init` first.\n");
        return 1;
    }

    read_head(current, sizeof(current));
    if (current[0] == '\0') {
        printf("No commits yet\n");
        return 0;
    }

    while (current[0] != '\0') {
        char *type = NULL;
        unsigned char *payload = NULL;
        size_t payload_len = 0;
        char *cursor;
        char next_parent[128];
        char message[512];

        next_parent[0] = '\0';
        message[0] = '\0';

        if (object_store_read(current, &type, &payload, &payload_len) != 0) {
            break;
        }
        if (strcmp(type, "commit") != 0) {
            free(type);
            free(payload);
            break;
        }

        cursor = (char *) payload;
        while (cursor < (char *) payload + payload_len) {
            char *line_end = strchr(cursor, '\n');
            size_t line_len;
            if (line_end == NULL) {
                line_end = (char *) payload + payload_len;
            }
            line_len = (size_t) (line_end - cursor);
            if (line_len == 0) {
                char *msg = line_end + 1;
                size_t msg_len = (size_t) (((char *) payload + payload_len) - msg);
                if (msg_len >= sizeof(message)) {
                    msg_len = sizeof(message) - 1;
                }
                memcpy(message, msg, msg_len);
                message[msg_len] = '\0';
                break;
            }

            if (strncmp(cursor, "parent ", 7) == 0) {
                size_t parent_len = line_len - 7;
                if (parent_len >= sizeof(next_parent)) {
                    parent_len = sizeof(next_parent) - 1;
                }
                memcpy(next_parent, cursor + 7, parent_len);
                next_parent[parent_len] = '\0';
            }

            cursor = line_end + 1;
        }

        printf("commit %s\n", current);
        printf("    %s\n\n", message[0] ? message : "(no message)");
        commit_count += 1;

        strncpy(current, next_parent, sizeof(current) - 1);
        current[sizeof(current) - 1] = '\0';
        free(type);
        free(payload);
    }

    if (commit_count == 0) {
        printf("No commits yet\n");
    }

    return 0;
}
