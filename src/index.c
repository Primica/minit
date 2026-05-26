#include "index.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define INDEX_MAGIC "MIDX"
#define INDEX_VERSION 2U

static int index_reserve(Index *index, size_t needed) {
    if (needed <= index->capacity) {
        return 0;
    }

    size_t new_capacity = index->capacity == 0 ? 16 : index->capacity * 2;
    while (new_capacity < needed) {
        new_capacity *= 2;
    }

    IndexEntry *grown = realloc(index->entries, new_capacity * sizeof(IndexEntry));
    if (grown == NULL) {
        return -1;
    }

    index->entries = grown;
    index->capacity = new_capacity;
    return 0;
}

void index_init(Index *index) {
    index->entries = NULL;
    index->count = 0;
    index->capacity = 0;
}

void index_free(Index *index) {
    size_t i;
    for (i = 0; i < index->count; ++i) {
        free(index->entries[i].path);
    }
    free(index->entries);
    index_init(index);
}

const IndexEntry *index_find(const Index *index, const char *path) {
    size_t i;
    for (i = 0; i < index->count; ++i) {
        if (strcmp(index->entries[i].path, path) == 0) {
            return &index->entries[i];
        }
    }
    return NULL;
}

static IndexEntry *index_find_mut(Index *index, const char *path) {
    size_t i;
    for (i = 0; i < index->count; ++i) {
        if (strcmp(index->entries[i].path, path) == 0) {
            return &index->entries[i];
        }
    }
    return NULL;
}

int index_upsert(Index *index, const char *path, uint64_t size, uint64_t mtime, uint64_t hash, const char *blob_oid) {
    IndexEntry *existing = index_find_mut(index, path);
    if (existing != NULL) {
        existing->size = size;
        existing->mtime = mtime;
        existing->hash = hash;
        strncpy(existing->blob_oid, blob_oid, 40);
        existing->blob_oid[40] = '\0';
        return 0;
    }

    if (index_reserve(index, index->count + 1) != 0) {
        return -1;
    }

    index->entries[index->count].path = strdup(path);
    if (index->entries[index->count].path == NULL) {
        return -1;
    }
    index->entries[index->count].size = size;
    index->entries[index->count].mtime = mtime;
    index->entries[index->count].hash = hash;
    strncpy(index->entries[index->count].blob_oid, blob_oid, 40);
    index->entries[index->count].blob_oid[40] = '\0';
    index->count += 1;
    return 0;
}

int index_remove(Index *index, const char *path) {
    size_t i;
    for (i = 0; i < index->count; ++i) {
        if (strcmp(index->entries[i].path, path) == 0) {
            free(index->entries[i].path);
            if (i + 1 < index->count) {
                memmove(&index->entries[i], &index->entries[i + 1], (index->count - i - 1) * sizeof(IndexEntry));
            }
            index->count -= 1;
            return 1;
        }
    }
    return 0;
}

int index_load(Index *index) {
    FILE *fp = fopen(MINIT_INDEX_PATH, "rb");
    char magic[4];
    uint32_t version;
    uint32_t count;
    uint32_t i;

    if (fp == NULL) {
        return -1;
    }

    if (fread(magic, sizeof(magic), 1, fp) != 1 || memcmp(magic, INDEX_MAGIC, sizeof(magic)) != 0) {
        fclose(fp);
        return -1;
    }

    if (fread(&version, sizeof(version), 1, fp) != 1 || version != INDEX_VERSION) {
        fclose(fp);
        return -1;
    }

    if (fread(&count, sizeof(count), 1, fp) != 1) {
        fclose(fp);
        return -1;
    }

    for (i = 0; i < count; ++i) {
        uint16_t path_len;
        char *path;
        uint64_t size;
        uint64_t mtime;
        uint64_t hash;
        char blob_oid[41];

        if (fread(&path_len, sizeof(path_len), 1, fp) != 1) {
            fclose(fp);
            return -1;
        }

        path = malloc((size_t) path_len + 1);
        if (path == NULL) {
            fclose(fp);
            return -1;
        }

        if (fread(path, sizeof(char), path_len, fp) != path_len) {
            free(path);
            fclose(fp);
            return -1;
        }
        path[path_len] = '\0';

        if (fread(&size, sizeof(size), 1, fp) != 1 ||
            fread(&mtime, sizeof(mtime), 1, fp) != 1 ||
            fread(&hash, sizeof(hash), 1, fp) != 1) {
            free(path);
            fclose(fp);
            return -1;
        }

        if (fread(blob_oid, sizeof(char), 40, fp) != 40) {
            free(path);
            fclose(fp);
            return -1;
        }
        blob_oid[40] = '\0';

        if (index_upsert(index, path, size, mtime, hash, blob_oid) != 0) {
            free(path);
            fclose(fp);
            return -1;
        }
        free(path);
    }

    fclose(fp);
    return 0;
}

static int write_index_file(const char *path, const Index *index) {
    FILE *fp = fopen(path, "wb");
    uint32_t version = INDEX_VERSION;
    uint32_t count = (uint32_t) index->count;
    size_t i;

    if (fp == NULL) {
        return -1;
    }

    if (fwrite(INDEX_MAGIC, 4, 1, fp) != 1 ||
        fwrite(&version, sizeof(version), 1, fp) != 1 ||
        fwrite(&count, sizeof(count), 1, fp) != 1) {
        fclose(fp);
        return -1;
    }

    for (i = 0; i < index->count; ++i) {
        uint16_t path_len = (uint16_t) strlen(index->entries[i].path);
        if (fwrite(&path_len, sizeof(path_len), 1, fp) != 1 ||
            fwrite(index->entries[i].path, sizeof(char), path_len, fp) != path_len ||
            fwrite(&index->entries[i].size, sizeof(uint64_t), 1, fp) != 1 ||
            fwrite(&index->entries[i].mtime, sizeof(uint64_t), 1, fp) != 1 ||
            fwrite(&index->entries[i].hash, sizeof(uint64_t), 1, fp) != 1 ||
            fwrite(index->entries[i].blob_oid, sizeof(char), 40, fp) != 40) {
            fclose(fp);
            return -1;
        }
    }

    fclose(fp);
    return 0;
}

int index_save(const Index *index) {
    return write_index_file(MINIT_INDEX_PATH, index);
}

int index_save_with_lock(const Index *index) {
    const char *lock_path = ".minit/index.lock";
    if (access(lock_path, F_OK) == 0) {
        return -1;
    }
    if (write_index_file(lock_path, index) != 0) {
        unlink(lock_path);
        return -1;
    }
    if (rename(lock_path, MINIT_INDEX_PATH) != 0) {
        unlink(lock_path);
        return -1;
    }
    return 0;
}
