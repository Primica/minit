#ifndef MINIT_OBJECT_STORE_H
#define MINIT_OBJECT_STORE_H

#include <stddef.h>

int object_store_init(void);
int object_store_write_blob_from_file(const char *path, char out_oid[41]);
int object_store_write_tree(const char *payload, size_t payload_len, char out_oid[41]);
int object_store_write_commit(const char *payload, size_t payload_len, char out_oid[41]);
int object_store_read(const char *oid, char **out_type, unsigned char **out_payload, size_t *out_len);
int object_store_verify(const char *oid);

#endif
