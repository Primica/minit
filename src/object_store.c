#include "object_store.h"

#include "sha1.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static int ensure_dir(const char *path) {
    if (mkdir(path, 0755) != 0 && access(path, F_OK) != 0) {
        return -1;
    }
    return 0;
}

int object_store_init(void) {
    if (ensure_dir(".minit") != 0) {
        return -1;
    }
    if (ensure_dir(".minit/objects") != 0) {
        return -1;
    }
    return 0;
}

static int write_object(const char *type, const unsigned char *payload, size_t payload_len, char out_oid[41]) {
    char header[64];
    unsigned char *store_buf;
    size_t header_len;
    size_t total_len;
    char dir_path[64];
    char file_path[96];
    FILE *fp;

    if (object_store_init() != 0) {
        return -1;
    }

    header_len = (size_t) snprintf(header, sizeof(header), "%s %zu", type, payload_len) + 1;
    total_len = header_len + payload_len;
    store_buf = malloc(total_len);
    if (store_buf == NULL) {
        return -1;
    }

    memcpy(store_buf, header, header_len);
    if (payload_len > 0) {
        memcpy(store_buf + header_len, payload, payload_len);
    }

    sha1_hex(store_buf, total_len, out_oid);
    snprintf(dir_path, sizeof(dir_path), ".minit/objects/%.2s", out_oid);
    if (ensure_dir(dir_path) != 0) {
        free(store_buf);
        return -1;
    }

    snprintf(file_path, sizeof(file_path), "%s/%s", dir_path, out_oid + 2);
    if (access(file_path, F_OK) == 0) {
        free(store_buf);
        return 0;
    }

    fp = fopen(file_path, "wb");
    if (fp == NULL) {
        free(store_buf);
        return -1;
    }

    if (fwrite(store_buf, 1, total_len, fp) != total_len) {
        fclose(fp);
        free(store_buf);
        return -1;
    }

    fclose(fp);
    free(store_buf);
    return 0;
}

int object_store_write_blob_from_file(const char *path, char out_oid[41]) {
    FILE *fp = fopen(path, "rb");
    unsigned char *buf;
    size_t cap = 4096;
    size_t len = 0;
    if (fp == NULL) {
        return -1;
    }
    buf = malloc(cap);
    if (buf == NULL) {
        fclose(fp);
        return -1;
    }

    for (;;) {
        size_t n;
        if (len == cap) {
            unsigned char *grown = realloc(buf, cap * 2);
            if (grown == NULL) {
                free(buf);
                fclose(fp);
                return -1;
            }
            buf = grown;
            cap *= 2;
        }
        n = fread(buf + len, 1, cap - len, fp);
        len += n;
        if (n == 0) {
            break;
        }
    }
    fclose(fp);

    if (write_object("blob", buf, len, out_oid) != 0) {
        free(buf);
        return -1;
    }
    free(buf);
    return 0;
}

int object_store_write_tree(const char *payload, size_t payload_len, char out_oid[41]) {
    return write_object("tree", (const unsigned char *) payload, payload_len, out_oid);
}

int object_store_write_commit(const char *payload, size_t payload_len, char out_oid[41]) {
    return write_object("commit", (const unsigned char *) payload, payload_len, out_oid);
}

int object_store_read(const char *oid, char **out_type, unsigned char **out_payload, size_t *out_len) {
    char path[96];
    FILE *fp;
    unsigned char *buf;
    long size;
    char *sep;
    char *nul;
    size_t type_len;
    size_t payload_len;
    char *type;
    unsigned char *payload;

    snprintf(path, sizeof(path), ".minit/objects/%.2s/%s", oid, oid + 2);
    fp = fopen(path, "rb");
    if (fp == NULL) {
        return -1;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return -1;
    }
    size = ftell(fp);
    if (size <= 0) {
        fclose(fp);
        return -1;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return -1;
    }
    buf = malloc((size_t) size);
    if (buf == NULL) {
        fclose(fp);
        return -1;
    }
    if (fread(buf, 1, (size_t) size, fp) != (size_t) size) {
        free(buf);
        fclose(fp);
        return -1;
    }
    fclose(fp);

    sep = strchr((char *) buf, ' ');
    nul = memchr(buf, '\0', (size_t) size);
    if (sep == NULL || nul == NULL || sep > nul) {
        free(buf);
        return -1;
    }
    type_len = (size_t) (sep - (char *) buf);
    type = malloc(type_len + 1);
    if (type == NULL) {
        free(buf);
        return -1;
    }
    memcpy(type, buf, type_len);
    type[type_len] = '\0';

    payload_len = (size_t) size - (size_t) (nul - (char *) buf) - 1;
    payload = malloc(payload_len + 1);
    if (payload == NULL) {
        free(type);
        free(buf);
        return -1;
    }
    memcpy(payload, nul + 1, payload_len);
    payload[payload_len] = '\0';

    *out_type = type;
    *out_payload = payload;
    *out_len = payload_len;
    free(buf);
    return 0;
}
