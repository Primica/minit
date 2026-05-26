#ifndef MINIT_FS_H
#define MINIT_FS_H

#include <stddef.h>

typedef struct {
    char **items;
    size_t count;
    size_t capacity;
} PathList;

void path_list_init(PathList *list);
void path_list_free(PathList *list);
int path_list_contains(const PathList *list, const char *path);
int path_list_push_unique(PathList *list, const char *path);

int collect_files(const char *input_path, PathList *out);
int path_is_ignored(const char *path);

unsigned long long file_size_bytes(const char *path);
unsigned long long file_mtime_seconds(const char *path);
unsigned long long file_hash_fnv1a(const char *path);

#if defined(MINIT_TEST_BUILD)
/* Reset the cached ignore rules so a different .minitignore */
/* can be loaded within the same process. Test-only.         */
void test_reset_ignore_rules(void);
#endif

#endif
