#include "sha1.h"

#include <stdint.h>
#include <string.h>

typedef struct {
    uint32_t h[5];
    uint64_t bit_len;
    unsigned char block[64];
    size_t block_len;
} Sha1Ctx;

static uint32_t rotl32(uint32_t x, uint32_t n) {
    return (x << n) | (x >> (32U - n));
}

static void sha1_transform(Sha1Ctx *ctx, const unsigned char block[64]) {
    uint32_t w[80];
    uint32_t a, b, c, d, e;
    int i;

    for (i = 0; i < 16; ++i) {
        w[i] = ((uint32_t) block[i * 4] << 24) |
               ((uint32_t) block[i * 4 + 1] << 16) |
               ((uint32_t) block[i * 4 + 2] << 8) |
               (uint32_t) block[i * 4 + 3];
    }
    for (i = 16; i < 80; ++i) {
        w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }

    a = ctx->h[0];
    b = ctx->h[1];
    c = ctx->h[2];
    d = ctx->h[3];
    e = ctx->h[4];

    for (i = 0; i < 80; ++i) {
        uint32_t f, k;
        uint32_t temp;
        if (i < 20) {
            f = (b & c) | ((~b) & d);
            k = 0x5A827999U;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1U;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCU;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6U;
        }
        temp = rotl32(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl32(b, 30);
        b = a;
        a = temp;
    }

    ctx->h[0] += a;
    ctx->h[1] += b;
    ctx->h[2] += c;
    ctx->h[3] += d;
    ctx->h[4] += e;
}

static void sha1_init(Sha1Ctx *ctx) {
    ctx->h[0] = 0x67452301U;
    ctx->h[1] = 0xEFCDAB89U;
    ctx->h[2] = 0x98BADCFEU;
    ctx->h[3] = 0x10325476U;
    ctx->h[4] = 0xC3D2E1F0U;
    ctx->bit_len = 0;
    ctx->block_len = 0;
}

static void sha1_update(Sha1Ctx *ctx, const unsigned char *data, size_t len) {
    size_t i;
    for (i = 0; i < len; ++i) {
        ctx->block[ctx->block_len++] = data[i];
        if (ctx->block_len == 64) {
            sha1_transform(ctx, ctx->block);
            ctx->bit_len += 512;
            ctx->block_len = 0;
        }
    }
}

static void sha1_final(Sha1Ctx *ctx, unsigned char out[20]) {
    size_t i;
    uint64_t bit_len = ctx->bit_len + (uint64_t) ctx->block_len * 8U;

    ctx->block[ctx->block_len++] = 0x80;
    if (ctx->block_len > 56) {
        while (ctx->block_len < 64) {
            ctx->block[ctx->block_len++] = 0;
        }
        sha1_transform(ctx, ctx->block);
        ctx->block_len = 0;
    }
    while (ctx->block_len < 56) {
        ctx->block[ctx->block_len++] = 0;
    }

    for (i = 0; i < 8; ++i) {
        ctx->block[63 - i] = (unsigned char) ((bit_len >> (8U * i)) & 0xFFU);
    }
    sha1_transform(ctx, ctx->block);

    for (i = 0; i < 5; ++i) {
        out[i * 4] = (unsigned char) ((ctx->h[i] >> 24) & 0xFFU);
        out[i * 4 + 1] = (unsigned char) ((ctx->h[i] >> 16) & 0xFFU);
        out[i * 4 + 2] = (unsigned char) ((ctx->h[i] >> 8) & 0xFFU);
        out[i * 4 + 3] = (unsigned char) (ctx->h[i] & 0xFFU);
    }
}

void sha1_hex(const unsigned char *data, size_t len, char out_hex[41]) {
    static const char *HEX = "0123456789abcdef";
    Sha1Ctx ctx;
    unsigned char digest[20];
    size_t i;

    sha1_init(&ctx);
    sha1_update(&ctx, data, len);
    sha1_final(&ctx, digest);

    for (i = 0; i < 20; ++i) {
        out_hex[i * 2] = HEX[(digest[i] >> 4) & 0xF];
        out_hex[i * 2 + 1] = HEX[digest[i] & 0xF];
    }
    out_hex[40] = '\0';
}
