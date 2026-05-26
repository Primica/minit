#include "test.h"
#include "test_helpers.h"

#include "../src/index.h"

/* ==========================================================
 * Index data-structure tests  (no FS needed except save/load)
 * ========================================================== */

TEST(init_sets_empty_state) {
    Index idx;
    index_init(&idx);
    ASSERT_NULL(idx.entries);
    ASSERT_SIZE_EQ(idx.count, 0);
    ASSERT_SIZE_EQ(idx.capacity, 0);
    index_free(&idx);
}

TEST(free_reinitialises) {
    Index idx;
    index_init(&idx);
    index_upsert(&idx, "a", 100, 1000, 42, "abc123def1234567890123456789012345678901");
    index_free(&idx);
    ASSERT_NULL(idx.entries);
    ASSERT_SIZE_EQ(idx.count, 0);
}

TEST(find_returns_null_for_empty_index) {
    Index idx;
    index_init(&idx);
    ASSERT_NULL(index_find(&idx, "anything"));
    index_free(&idx);
}

TEST(upsert_adds_new_entry) {
    Index idx;
    index_init(&idx);
    ASSERT_INT_EQ(index_upsert(&idx, "file.txt", 42, 1000, 12345, "aabbccddaabbccddaabbccddaabbccddaabbccdd"), 0);
    ASSERT_SIZE_EQ(idx.count, 1);
    ASSERT_STR_EQ(idx.entries[0].path, "file.txt");
    ASSERT_UINT_EQ(idx.entries[0].size, 42);
    ASSERT_UINT_EQ(idx.entries[0].mtime, 1000);
    ASSERT_UINT_EQ(idx.entries[0].hash, 12345);
    ASSERT_STR_EQ(idx.entries[0].blob_oid, "aabbccddaabbccddaabbccddaabbccddaabbccdd");
    index_free(&idx);
}

TEST(upsert_updates_existing_entry) {
    Index idx;
    index_init(&idx);
    index_upsert(&idx, "f", 10, 1, 100, "1111111111111111111111111111111111111111");
    index_upsert(&idx, "f", 99, 9, 999, "2222222222222222222222222222222222222222");
    ASSERT_SIZE_EQ(idx.count, 1);
    ASSERT_UINT_EQ(idx.entries[0].size, 99);
    ASSERT_UINT_EQ(idx.entries[0].mtime, 9);
    ASSERT_UINT_EQ(idx.entries[0].hash, 999);
    ASSERT_STR_EQ(idx.entries[0].blob_oid, "2222222222222222222222222222222222222222");
    index_free(&idx);
}

TEST(upsert_multiple_entries) {
    Index idx;
    index_init(&idx);
    ASSERT_INT_EQ(index_upsert(&idx, "a", 1, 1, 1, "0000000000000000000000000000000000000001"), 0);
    ASSERT_INT_EQ(index_upsert(&idx, "b", 2, 2, 2, "0000000000000000000000000000000000000002"), 0);
    ASSERT_INT_EQ(index_upsert(&idx, "c", 3, 3, 3, "0000000000000000000000000000000000000003"), 0);
    ASSERT_SIZE_EQ(idx.count, 3);
    ASSERT_STR_EQ(index_find(&idx, "a")->path, "a");
    ASSERT_STR_EQ(index_find(&idx, "b")->path, "b");
    ASSERT_STR_EQ(index_find(&idx, "c")->path, "c");
    index_free(&idx);
}

TEST(find_returns_entry_when_exists) {
    Index idx;
    const IndexEntry *e;
    index_init(&idx);
    index_upsert(&idx, "found", 7, 8, 9, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    e = index_find(&idx, "found");
    ASSERT_NOT_NULL(e);
    ASSERT_STR_EQ(e->path, "found");
    ASSERT_UINT_EQ(e->size, 7);
    index_free(&idx);
}

TEST(find_returns_null_when_missing) {
    Index idx;
    index_init(&idx);
    index_upsert(&idx, "present", 0, 0, 0, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
    ASSERT_NULL(index_find(&idx, "missing"));
    index_free(&idx);
}

TEST(remove_removes_existing_entry) {
    Index idx;
    index_init(&idx);
    index_upsert(&idx, "gone", 1, 1, 1, "cccccccccccccccccccccccccccccccccccccccc");
    ASSERT_INT_EQ(index_remove(&idx, "gone"), 1);
    ASSERT_NULL(index_find(&idx, "gone"));
    ASSERT_SIZE_EQ(idx.count, 0);
    index_free(&idx);
}

TEST(remove_non_existent_returns_zero) {
    Index idx;
    index_init(&idx);
    ASSERT_INT_EQ(index_remove(&idx, "nothing"), 0);
    index_free(&idx);
}

TEST(remove_from_middle_maintains_order) {
    Index idx;
    index_init(&idx);
    index_upsert(&idx, "a", 1, 1, 1, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    index_upsert(&idx, "b", 2, 2, 2, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
    index_upsert(&idx, "c", 3, 3, 3, "cccccccccccccccccccccccccccccccccccccccc");
    ASSERT_INT_EQ(index_remove(&idx, "b"), 1);
    ASSERT_SIZE_EQ(idx.count, 2);
    ASSERT_STR_EQ(idx.entries[0].path, "a");
    ASSERT_STR_EQ(idx.entries[1].path, "c");
    index_free(&idx);
}

/* ==========================================================
 * Index serialisation round-trips  (needs temp dir)
 * ========================================================== */

TEST(save_and_load_roundtrip) {
    char *orig = chdir_temp_dir();
    Index write_idx, read_idx;

    /* Initialise repo environment */
    mkdir(MINIT_DIR, 0755);

    index_init(&write_idx);
    index_upsert(&write_idx, "main.c", 1234, 5678, 999999,
                 "deadbeefdeadbeefdeadbeefdeadbeefdeadbeef");
    index_upsert(&write_idx, "lib.h", 56, 9012, 888888,
                 "cafebabecafebabecafebabecafebabecafebabe");
    ASSERT_INT_EQ(index_save(&write_idx), 0);
    index_free(&write_idx);

    index_init(&read_idx);
    ASSERT_INT_EQ(index_load(&read_idx), 0);
    ASSERT_SIZE_EQ(read_idx.count, 2);

    {
        const IndexEntry *e1 = index_find(&read_idx, "main.c");
        ASSERT_NOT_NULL(e1);
        ASSERT_UINT_EQ(e1->size, 1234);
        ASSERT_UINT_EQ(e1->mtime, 5678);
        ASSERT_UINT_EQ(e1->hash, 999999);
        ASSERT_STR_EQ(e1->blob_oid, "deadbeefdeadbeefdeadbeefdeadbeefdeadbeef");
    }
    {
        const IndexEntry *e2 = index_find(&read_idx, "lib.h");
        ASSERT_NOT_NULL(e2);
        ASSERT_UINT_EQ(e2->size, 56);
        ASSERT_UINT_EQ(e2->mtime, 9012);
        ASSERT_UINT_EQ(e2->hash, 888888);
        ASSERT_STR_EQ(e2->blob_oid, "cafebabecafebabecafebabecafebabecafebabe");
    }

    index_free(&read_idx);
    chdir(orig);
    free(orig);
}

TEST(save_and_load_empty_index) {
    char *orig = chdir_temp_dir();
    Index write_idx, read_idx;

    mkdir(MINIT_DIR, 0755);

    index_init(&write_idx);
    ASSERT_INT_EQ(index_save(&write_idx), 0);
    index_free(&write_idx);

    index_init(&read_idx);
    ASSERT_INT_EQ(index_load(&read_idx), 0);
    ASSERT_SIZE_EQ(read_idx.count, 0);
    index_free(&read_idx);

    chdir(orig);
    free(orig);
}

TEST(load_nonexistent_index_returns_error) {
    Index idx;
    index_init(&idx);
    ASSERT_INT_EQ(index_load(&idx), -1);
    index_free(&idx);
}

TEST(save_with_lock_roundtrip) {
    char *orig = chdir_temp_dir();
    Index write_idx, read_idx;

    mkdir(MINIT_DIR, 0755);

    index_init(&write_idx);
    ASSERT_INT_EQ(index_upsert(&write_idx, "locked.c", 12, 34, 56,
                               "1111222233334444555566667777888899990000"), 0);
    ASSERT_INT_EQ(index_save_with_lock(&write_idx), 0);
    index_free(&write_idx);

    index_init(&read_idx);
    ASSERT_INT_EQ(index_load(&read_idx), 0);
    ASSERT_NOT_NULL(index_find(&read_idx, "locked.c"));
    index_free(&read_idx);

    chdir(orig);
    free(orig);
}

TEST(save_with_lock_fails_if_lock_exists) {
    char *orig = chdir_temp_dir();
    Index idx;

    mkdir(MINIT_DIR, 0755);
    write_test_file(".minit/index.lock", "busy");

    index_init(&idx);
    ASSERT_INT_EQ(index_upsert(&idx, "x", 1, 2, 3,
                               "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), 0);
    ASSERT_INT_EQ(index_save_with_lock(&idx), -1);
    index_free(&idx);

    chdir(orig);
    free(orig);
}

/* ---- suite ---- */

SUITE(index) {
    RUN_TEST(init_sets_empty_state);
    RUN_TEST(free_reinitialises);
    RUN_TEST(find_returns_null_for_empty_index);
    RUN_TEST(upsert_adds_new_entry);
    RUN_TEST(upsert_updates_existing_entry);
    RUN_TEST(upsert_multiple_entries);
    RUN_TEST(find_returns_entry_when_exists);
    RUN_TEST(find_returns_null_when_missing);
    RUN_TEST(remove_removes_existing_entry);
    RUN_TEST(remove_non_existent_returns_zero);
    RUN_TEST(remove_from_middle_maintains_order);
    RUN_TEST(save_and_load_roundtrip);
    RUN_TEST(save_and_load_empty_index);
    RUN_TEST(load_nonexistent_index_returns_error);
    RUN_TEST(save_with_lock_roundtrip);
    RUN_TEST(save_with_lock_fails_if_lock_exists);
}

int main(void) {
    g_tests_run = 0;
    g_tests_passed = 0;
    g_tests_failed = 0;
    RUN_SUITE(index);
    return test_summary();
}
