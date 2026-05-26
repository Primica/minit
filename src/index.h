#ifndef MINIT_INDEX_H
#define MINIT_INDEX_H

#include <stddef.h>
#include <stdint.h>

#define MINIT_DIR ".minit"
#define MINIT_INDEX_PATH ".minit/index"

typedef struct {
    char *path;
    uint64_t size;
    uint64_t mtime;
    uint64_t hash;
    char blob_oid[41];
} IndexEntry;

typedef struct {
    IndexEntry *entries;
    size_t count;
    size_t capacity;
} Index;

void index_init(Index *index);
void index_free(Index *index);

int index_load(Index *index);
int index_save(const Index *index);
int index_save_with_lock(const Index *index);
int index_upsert(Index *index, const char *path, uint64_t size, uint64_t mtime, uint64_t hash, const char *blob_oid);
int index_remove(Index *index, const char *path);
const IndexEntry *index_find(const Index *index, const char *path);

#endif
