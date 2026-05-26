#ifndef MINIT_SHA1_H
#define MINIT_SHA1_H

#include <stddef.h>

void sha1_hex(const unsigned char *data, size_t len, char out_hex[41]);

#endif
