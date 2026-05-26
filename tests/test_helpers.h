#ifndef MINIT_TEST_HELPERS_H
#define MINIT_TEST_HELPERS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>

static void write_test_file(const char *path, const char *content) {
    FILE *fp = fopen(path, "w");
    if (fp == NULL) { perror("fopen"); exit(1); }
    fputs(content, fp);
    fclose(fp);
}

static void rmtree(const char *path) {
    DIR *dir = opendir(path);
    struct dirent *entry;
    if (dir == NULL) return;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char child[1024];
        snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        struct stat st;
        if (lstat(child, &st) != 0) continue;
        if (S_ISDIR(st.st_mode))
            rmtree(child);
        else
            unlink(child);
    }
    closedir(dir);
    rmdir(path);
}

static char *create_temp_dir(void) {
    char template[] = "/tmp/minit_test_XXXXXX";
    char *result = mkdtemp(template);
    if (result == NULL) { perror("mkdtemp"); exit(1); }
    return strdup(result);
}

/* Returns original cwd for later restore. Caller must free(). */
static char *chdir_temp_dir(void) {
    char *dir = create_temp_dir();
    char *orig = getcwd(NULL, 0);
    if (chdir(dir) != 0) { perror("chdir"); exit(1); }
    free(dir);
    return orig;
}

#endif /* MINIT_TEST_HELPERS_H */
