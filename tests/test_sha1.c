#include "test.h"

/* include the unit-under-test directly */
#include "../src/sha1.h"

/* ==========================================================
 * Known SHA-1 test vectors from FIPS 180-1 / RFC 3174
 * ========================================================== */

TEST(empty_string) {
    char hex[41];
    sha1_hex((const unsigned char *)"", 0, hex);
    ASSERT_STR_EQ(hex, "da39a3ee5e6b4b0d3255bfef95601890afd80709");
}

TEST(abc) {
    char hex[41];
    sha1_hex((const unsigned char *)"abc", 3, hex);
    ASSERT_STR_EQ(hex, "a9993e364706816aba3e25717850c26c9cd0d89d");
}

TEST(nist_448_bits) {
    /* "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq" = 448 bits */
    const char *msg = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    char hex[41];
    sha1_hex((const unsigned char *)msg, strlen(msg), hex);
    ASSERT_STR_EQ(hex, "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
}

TEST(single_char) {
    char hex[41];
    sha1_hex((const unsigned char *)"a", 1, hex);
    ASSERT_STR_EQ(hex, "86f7e437faa5a7fce15d1ddcb9eaeaea377667b8");
}

TEST(numbers) {
    char hex[41];
    sha1_hex((const unsigned char *)"0123456789", 10, hex);
    ASSERT_STR_EQ(hex, "87acec17cd9dcd20a716cc2cf67417b71c8a7016");
}

TEST(exact_64_bytes_one_block) {
    /* 64 bytes of 'a' — exactly one SHA-1 block */
    char buf[65];
    char hex[41];
    memset(buf, 'a', 64);
    buf[64] = '\0';
    sha1_hex((const unsigned char *)buf, 64, hex);
    ASSERT_STR_EQ(hex, "0098ba824b5c16427bd7a1122a5a442a25ec644d");
}

TEST(multi_block) {
    /* 1 000 000 repetitions of 'a' — NIST test vector for multi-block */
    size_t n = 1000000;
    char *buf = malloc(n);
    char hex[41];
    if (buf == NULL) return;
    memset(buf, 'a', n);
    sha1_hex((const unsigned char *)buf, n, hex);
    ASSERT_STR_EQ(hex, "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    free(buf);
}

TEST(binary_data_with_nulls) {
    unsigned char data[] = {0x00, 0x01, 0x02, 0xFF, 0xFE, 0x00, 0x7F};
    char hex[41];
    sha1_hex(data, 7, hex);
    ASSERT_STR_EQ(hex, "3ec2a690cd28156dd7c6d710ce7a933f7e885b45");
}

TEST(longer_than_64k) {
    /* stress test: 100 KB of random-ish data */
    size_t n = 100 * 1024;
    char *buf = malloc(n);
    char hex[41];
    size_t i;
    if (buf == NULL) return;
    for (i = 0; i < n; ++i) buf[i] = (char)(i & 0xFF);
    sha1_hex((const unsigned char *)buf, n, hex);
    ASSERT_STR_EQ(hex, "8b77024839e8dbd39af4052466122d9ec5d90aac");
    free(buf);
}

TEST(deterministic) {
    char hex1[41], hex2[41];
    sha1_hex((const unsigned char *)"deterministic", 13, hex1);
    sha1_hex((const unsigned char *)"deterministic", 13, hex2);
    ASSERT_STR_EQ(hex1, hex2);
}

/* ---- suite ---- */

SUITE(sha1) {
    RUN_TEST(empty_string);
    RUN_TEST(single_char);
    RUN_TEST(abc);
    RUN_TEST(nist_448_bits);
    RUN_TEST(numbers);
    RUN_TEST(exact_64_bytes_one_block);
    RUN_TEST(multi_block);
    RUN_TEST(binary_data_with_nulls);
    RUN_TEST(longer_than_64k);
    RUN_TEST(deterministic);
}

int main(void) {
    g_tests_run = 0;
    g_tests_passed = 0;
    g_tests_failed = 0;
    RUN_SUITE(sha1);
    return test_summary();
}
