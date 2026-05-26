#include "test.h"
#include "test_helpers.h"

#include "../src/object_store.h"

/* ==========================================================
 * Object store tests  (all need a temporary .minit/objects)
 * ========================================================== */

TEST(init_creates_objects_directory) {
    char *orig = chdir_temp_dir();
    struct stat st;
    ASSERT_INT_EQ(object_store_init(), 0);
    ASSERT_INT_EQ(stat(".minit/objects", &st), 0);
    ASSERT_TRUE(S_ISDIR(st.st_mode));
    chdir(orig);
    free(orig);
}

TEST(write_and_read_blob) {
    char *orig = chdir_temp_dir();
    char blob_oid[41];
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;

    mkdir(".minit", 0755);
    object_store_init();
    write_test_file("data.bin", "hello object store");

    ASSERT_INT_EQ(object_store_write_blob_from_file("data.bin", blob_oid), 0);
    ASSERT_INT_EQ((int)strlen(blob_oid), 40);

    ASSERT_INT_EQ(object_store_read(blob_oid, &type, &payload, &len), 0);
    ASSERT_STR_EQ(type, "blob");
    ASSERT_SIZE_EQ(len, 18);      /* "hello object store" = 18 bytes */
    ASSERT_INT_EQ(memcmp(payload, "hello object store", 18), 0);

    free(type);
    free(payload);
    chdir(orig);
    free(orig);
}

TEST(write_and_read_tree) {
    char *orig = chdir_temp_dir();
    char tree_oid[41];
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;
    const char *tree_content = "100644 blob aabbccdd\tfile.txt\n";

    mkdir(".minit", 0755);
    object_store_init();

    ASSERT_INT_EQ(object_store_write_tree(tree_content, strlen(tree_content), tree_oid), 0);
    ASSERT_INT_EQ((int)strlen(tree_oid), 40);

    ASSERT_INT_EQ(object_store_read(tree_oid, &type, &payload, &len), 0);
    ASSERT_STR_EQ(type, "tree");
    ASSERT_SIZE_EQ(len, strlen(tree_content));
    ASSERT_INT_EQ(memcmp(payload, tree_content, len), 0);

    free(type);
    free(payload);
    chdir(orig);
    free(orig);
}

TEST(write_and_read_commit) {
    char *orig = chdir_temp_dir();
    char commit_oid[41];
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;
    const char *commit_content =
        "tree abcdef\n"
        "author test\n"
        "committer test\n\n"
        "initial commit\n";

    mkdir(".minit", 0755);
    object_store_init();

    ASSERT_INT_EQ(object_store_write_commit(commit_content, strlen(commit_content), commit_oid), 0);

    ASSERT_INT_EQ(object_store_read(commit_oid, &type, &payload, &len), 0);
    ASSERT_STR_EQ(type, "commit");
    ASSERT_STR_EQ((const char *)payload, "tree abcdef\nauthor test\ncommitter test\n\ninitial commit\n");

    free(type);
    free(payload);
    chdir(orig);
    free(orig);
}

TEST(read_nonexistent_oid_returns_error) {
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;
    ASSERT_INT_EQ(object_store_read("0000000000000000000000000000000000000000",
                                    &type, &payload, &len), -1);
}

TEST(write_blob_deterministic_oid) {
    char *orig = chdir_temp_dir();
    char oid1[41], oid2[41];

    mkdir(".minit", 0755);
    object_store_init();
    write_test_file("a.txt", "data");
    write_test_file("b.txt", "data");

    ASSERT_INT_EQ(object_store_write_blob_from_file("a.txt", oid1), 0);
    ASSERT_INT_EQ(object_store_write_blob_from_file("b.txt", oid2), 0);
    ASSERT_STR_EQ(oid1, oid2);  /* same content → same OID */

    chdir(orig);
    free(orig);
}

TEST(write_blob_idempotent_no_duplicate_file) {
    /* writing the same blob twice should not error */
    char *orig = chdir_temp_dir();
    char oid[41];

    mkdir(".minit", 0755);
    object_store_init();
    write_test_file("x.txt", "dedup");

    ASSERT_INT_EQ(object_store_write_blob_from_file("x.txt", oid), 0);
    ASSERT_INT_EQ(object_store_write_blob_from_file("x.txt", oid), 0);

    chdir(orig);
    free(orig);
}

TEST(write_empty_blob) {
    char *orig = chdir_temp_dir();
    char blob_oid[41];
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;

    mkdir(".minit", 0755);
    object_store_init();
    write_test_file("empty.txt", "");

    ASSERT_INT_EQ(object_store_write_blob_from_file("empty.txt", blob_oid), 0);
    ASSERT_INT_EQ(object_store_read(blob_oid, &type, &payload, &len), 0);
    ASSERT_STR_EQ(type, "blob");
    ASSERT_SIZE_EQ(len, 0);

    free(type);
    free(payload);
    chdir(orig);
    free(orig);
}

TEST(write_blob_large_file) {
    char *orig = chdir_temp_dir();
    char blob_oid[41];
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;
    size_t i;
    size_t n = 100000;

    mkdir(".minit", 0755);
    object_store_init();

    /* Write a 100 KB file */
    {
        FILE *fp = fopen("large.bin", "wb");
        for (i = 0; i < n; ++i) {
            unsigned char b = (unsigned char)(i & 0xFF);
            fwrite(&b, 1, 1, fp);
        }
        fclose(fp);
    }

    ASSERT_INT_EQ(object_store_write_blob_from_file("large.bin", blob_oid), 0);
    ASSERT_INT_EQ(object_store_read(blob_oid, &type, &payload, &len), 0);
    ASSERT_SIZE_EQ(len, n);

    for (i = 0; i < n; ++i) {
        if (payload[i] != (unsigned char)(i & 0xFF)) {
            ASSERT_INT_EQ(payload[i], (unsigned char)(i & 0xFF)); /* will fail */
            break;
        }
    }

    free(type);
    free(payload);
    chdir(orig);
    free(orig);
}

TEST(multiple_objects_get_unique_oids) {
    char *orig = chdir_temp_dir();
    char oid_a[41], oid_b[41];

    mkdir(".minit", 0755);
    object_store_init();
    write_test_file("a.txt", "alpha");
    write_test_file("b.txt", "beta");

    object_store_write_blob_from_file("a.txt", oid_a);
    object_store_write_blob_from_file("b.txt", oid_b);
    ASSERT_TRUE(strcmp(oid_a, oid_b) != 0);

    chdir(orig);
    free(orig);
}

TEST(verify_detects_valid_and_corrupt_object) {
    char *orig = chdir_temp_dir();
    char oid[41];
    char path[128];

    mkdir(".minit", 0755);
    object_store_init();
    write_test_file("x.txt", "verify-me");

    ASSERT_INT_EQ(object_store_write_blob_from_file("x.txt", oid), 0);
    ASSERT_INT_EQ(object_store_verify(oid), 0);

    snprintf(path, sizeof(path), ".minit/objects/%.2s/%s", oid, oid + 2);
    {
        FILE *fp = fopen(path, "r+b");
        ASSERT_NOT_NULL(fp);
        ASSERT_INT_EQ(fseek(fp, -1, SEEK_END), 0);
        {
            unsigned char bad = 'X';
            ASSERT_SIZE_EQ(fwrite(&bad, 1, 1, fp), 1);
        }
        fclose(fp);
    }

    ASSERT_INT_EQ(object_store_verify(oid), -1);

    chdir(orig);
    free(orig);
}

TEST(read_rejects_invalid_oid_format) {
    char *type = NULL;
    unsigned char *payload = NULL;
    size_t len = 0;

    ASSERT_INT_EQ(object_store_read("not-an-oid", &type, &payload, &len), -1);
}

/* ---- suite ---- */

SUITE(object_store) {
    RUN_TEST(init_creates_objects_directory);
    RUN_TEST(write_and_read_blob);
    RUN_TEST(write_and_read_tree);
    RUN_TEST(write_and_read_commit);
    RUN_TEST(read_nonexistent_oid_returns_error);
    RUN_TEST(write_blob_deterministic_oid);
    RUN_TEST(write_blob_idempotent_no_duplicate_file);
    RUN_TEST(write_empty_blob);
    RUN_TEST(write_blob_large_file);
    RUN_TEST(multiple_objects_get_unique_oids);
    RUN_TEST(verify_detects_valid_and_corrupt_object);
    RUN_TEST(read_rejects_invalid_oid_format);
}

int main(void) {
    g_tests_run = 0;
    g_tests_passed = 0;
    g_tests_failed = 0;
    RUN_SUITE(object_store);
    return test_summary();
}
