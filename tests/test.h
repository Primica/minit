#ifndef MINIT_TEST_H
#define MINIT_TEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>

/* Global test state — defined once in each test .c file */
int g_tests_run;
int g_tests_passed;
int g_tests_failed;
jmp_buf g_test_abort;

/* ---- assertions ---- */

#define ASSERT(cond) do {                                                   \
    if (!(cond)) {                                                          \
        fprintf(stderr, "  FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        longjmp(g_test_abort, 1);                                           \
    }                                                                       \
} while (0)

#define ASSERT_INT_EQ(a, b) do {                                                    \
    long long _a = (long long)(a);                                                  \
    long long _b = (long long)(b);                                                  \
    if (_a != _b) {                                                                 \
        fprintf(stderr, "  FAIL: %s:%d: expected %lld, got %lld\n",                 \
                __FILE__, __LINE__, _b, _a);                                        \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

#define ASSERT_UINT_EQ(a, b) do {                                                   \
    unsigned long long _a = (unsigned long long)(a);                                \
    unsigned long long _b = (unsigned long long)(b);                                \
    if (_a != _b) {                                                                 \
        fprintf(stderr, "  FAIL: %s:%d: expected %llu, got %llu\n",                 \
                __FILE__, __LINE__, _b, _a);                                        \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

#define ASSERT_SIZE_EQ(a, b) do {                                                   \
    size_t _a = (size_t)(a);                                                        \
    size_t _b = (size_t)(b);                                                        \
    if (_a != _b) {                                                                 \
        fprintf(stderr, "  FAIL: %s:%d: expected %zu, got %zu\n",                   \
                __FILE__, __LINE__, _b, _a);                                        \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

#define ASSERT_STR_EQ(a, b) do {                                                    \
    const char *_a = (a);                                                           \
    const char *_b = (b);                                                           \
    if (strcmp(_a, _b) != 0) {                                                      \
        fprintf(stderr, "  FAIL: %s:%d: expected '%s', got '%s'\n",                 \
                __FILE__, __LINE__, _b, _a);                                        \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

#define ASSERT_NULL(ptr) do {                                                       \
    if ((ptr) != NULL) {                                                            \
        fprintf(stderr, "  FAIL: %s:%d: expected NULL\n", __FILE__, __LINE__);      \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

#define ASSERT_NOT_NULL(ptr) do {                                                   \
    if ((ptr) == NULL) {                                                            \
        fprintf(stderr, "  FAIL: %s:%d: expected non-NULL\n", __FILE__, __LINE__);  \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) do {                                                     \
    if ((cond)) {                                                                   \
        fprintf(stderr, "  FAIL: %s:%d: expected false: %s\n",                     \
                __FILE__, __LINE__, #cond);                                         \
        longjmp(g_test_abort, 1);                                                   \
    }                                                                               \
} while (0)

/* ---- test case ---- */

#define TEST(name) static void test_##name(void)

#define RUN_TEST(name) do {                 \
    g_tests_run++;                          \
    printf("  %s ... ", #name);             \
    fflush(stdout);                         \
    if (setjmp(g_test_abort) == 0) {        \
        test_##name();                      \
        printf("PASSED\n");                 \
        g_tests_passed++;                   \
    } else {                                \
        printf("FAILED\n");                 \
        g_tests_failed++;                   \
    }                                       \
} while (0)

/* ---- suite ---- */

#define SUITE(name) void suite_##name(void)

#define RUN_SUITE(name) do {            \
    printf("\n>> %s <<\n", #name);      \
    suite_##name();                     \
} while (0)

static int test_summary(void) {
    printf("\nResults: %d/%d passed, %d failed\n",
           g_tests_passed, g_tests_run, g_tests_failed);
    return g_tests_failed > 0 ? 1 : 0;
}

#endif /* MINIT_TEST_H */
