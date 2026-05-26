#include "test.h"
#include "test_helpers.h"

#include "../src/fs.h"

/* ==========================================================
 * PathList unit tests  (pure data structure, no FS needed)
 * ========================================================== */

TEST(path_list_init_sets_empty_state) {
    PathList list;
    path_list_init(&list);
    ASSERT_NULL(list.items);
    ASSERT_SIZE_EQ(list.count, 0);
    ASSERT_SIZE_EQ(list.capacity, 0);
    path_list_free(&list);
}

TEST(path_list_free_reinitialises) {
    PathList list;
    path_list_init(&list);
    path_list_push_unique(&list, "a");
    path_list_free(&list);
    ASSERT_NULL(list.items);
    ASSERT_SIZE_EQ(list.count, 0);
}

TEST(path_list_push_unique_adds_item) {
    PathList list;
    path_list_init(&list);
    ASSERT_INT_EQ(path_list_push_unique(&list, "hello"), 0);
    ASSERT_SIZE_EQ(list.count, 1);
    ASSERT_STR_EQ(list.items[0], "hello");
    path_list_free(&list);
}

TEST(path_list_push_unique_no_duplicates) {
    PathList list;
    path_list_init(&list);
    ASSERT_INT_EQ(path_list_push_unique(&list, "a"), 0);
    ASSERT_INT_EQ(path_list_push_unique(&list, "a"), 0);
    ASSERT_SIZE_EQ(list.count, 1);
    path_list_free(&list);
}

TEST(path_list_push_unique_multiple) {
    PathList list;
    path_list_init(&list);
    ASSERT_INT_EQ(path_list_push_unique(&list, "a"), 0);
    ASSERT_INT_EQ(path_list_push_unique(&list, "b"), 0);
    ASSERT_INT_EQ(path_list_push_unique(&list, "c"), 0);
    ASSERT_SIZE_EQ(list.count, 3);
    ASSERT_STR_EQ(list.items[0], "a");
    ASSERT_STR_EQ(list.items[1], "b");
    ASSERT_STR_EQ(list.items[2], "c");
    path_list_free(&list);
}

TEST(path_list_contains_true_when_present) {
    PathList list;
    path_list_init(&list);
    path_list_push_unique(&list, "foo");
    ASSERT_INT_EQ(path_list_contains(&list, "foo"), 1);
    path_list_free(&list);
}

TEST(path_list_contains_false_when_absent) {
    PathList list;
    path_list_init(&list);
    ASSERT_INT_EQ(path_list_contains(&list, "nope"), 0);
    path_list_free(&list);
}

TEST(path_list_contains_empty_list) {
    PathList list;
    path_list_init(&list);
    ASSERT_INT_EQ(path_list_contains(&list, "x"), 0);
    path_list_free(&list);
}

/* ==========================================================
 * file_size_bytes / file_mtime / file_hash with real files
 * ========================================================== */

TEST(file_size_bytes_regular_file) {
    char *orig = chdir_temp_dir();
    write_test_file("test.txt", "hello world\n");
    ASSERT_UINT_EQ(file_size_bytes("test.txt"), 12);
    chdir(orig);
    free(orig);
}

TEST(file_size_bytes_nonexistent_returns_zero) {
    ASSERT_UINT_EQ(file_size_bytes("/tmp/___nonexistent___"), 0);
}

TEST(file_mtime_seconds_returns_nonzero_for_existing_file) {
    char *orig = chdir_temp_dir();
    write_test_file("test.txt", "x");
    ASSERT_TRUE(file_mtime_seconds("test.txt") > 0);
    chdir(orig);
    free(orig);
}

TEST(file_hash_fnv1a_is_deterministic) {
    char *orig = chdir_temp_dir();
    write_test_file("a.txt", "same content");
    unsigned long long h1 = file_hash_fnv1a("a.txt");
    unsigned long long h2 = file_hash_fnv1a("a.txt");
    ASSERT_UINT_EQ(h1, h2);
    chdir(orig);
    free(orig);
}

TEST(file_hash_fnv1a_differs_for_different_content) {
    char *orig = chdir_temp_dir();
    write_test_file("f1.txt", "content a");
    write_test_file("f2.txt", "content b");
    ASSERT_TRUE(file_hash_fnv1a("f1.txt") != file_hash_fnv1a("f2.txt"));
    chdir(orig);
    free(orig);
}

TEST(file_hash_fnv1a_nonexistent_returns_zero) {
    ASSERT_UINT_EQ(file_hash_fnv1a("/tmp/___no_such_file___"), 0);
}

/* ==========================================================
 * collect_files
 * ========================================================== */

TEST(collect_files_single_file) {
    char *orig = chdir_temp_dir();
    PathList files;
    write_test_file("foo.c", "int main(void) { return 0; }\n");
    path_list_init(&files);
    ASSERT_INT_EQ(collect_files("foo.c", &files), 0);
    ASSERT_SIZE_EQ(files.count, 1);
    ASSERT_STR_EQ(files.items[0], "foo.c");
    path_list_free(&files);
    chdir(orig);
    free(orig);
}

TEST(collect_files_directory) {
    char *orig = chdir_temp_dir();
    PathList files;
    mkdir("subdir", 0755);
    write_test_file("subdir/a.c", "a");
    write_test_file("subdir/b.c", "b");
    write_test_file("root.c", "root");
    path_list_init(&files);
    ASSERT_INT_EQ(collect_files("subdir", &files), 0);
    ASSERT_SIZE_EQ(files.count, 2);
    ASSERT_TRUE(path_list_contains(&files, "subdir/a.c"));
    ASSERT_TRUE(path_list_contains(&files, "subdir/b.c"));
    path_list_free(&files);
    chdir(orig);
    free(orig);
}

TEST(collect_files_skips_minit_directory) {
    char *orig = chdir_temp_dir();
    PathList files;
    mkdir(".minit", 0755);
    write_test_file(".minit/HEAD", "ref");
    write_test_file("real.c", "x");
    path_list_init(&files);
    ASSERT_INT_EQ(collect_files(".", &files), 0);
    ASSERT_SIZE_EQ(files.count, 1);
    ASSERT_STR_EQ(files.items[0], "real.c");
    path_list_free(&files);
    chdir(orig);
    free(orig);
}

TEST(collect_files_ignores_minitignore_patterns) {
    char *orig = chdir_temp_dir();
    PathList files;
    test_reset_ignore_rules();
    write_test_file(".minitignore", "*.log\nbuild/\n");
    write_test_file("main.c", "x");
    write_test_file("debug.log", "logs");
    mkdir("build", 0755);
    write_test_file("build/out.o", "obj");
    path_list_init(&files);
    ASSERT_INT_EQ(collect_files(".", &files), 0);
    ASSERT_SIZE_EQ(files.count, 2);
    ASSERT_TRUE(path_list_contains(&files, "main.c"));
    ASSERT_TRUE(path_list_contains(&files, ".minitignore"));
    path_list_free(&files);
    chdir(orig);
    free(orig);
}

TEST(collect_files_skips_dot_minitignore_itself_not_ignored) {
    /* .minitignore should NOT be ignored itself */
    char *orig = chdir_temp_dir();
    PathList files;
    test_reset_ignore_rules();
    write_test_file(".minitignore", "*.o\n");
    write_test_file("main.c", "x");
    path_list_init(&files);
    ASSERT_INT_EQ(collect_files(".", &files), 0);
    ASSERT_TRUE(path_list_contains(&files, ".minitignore"));
    path_list_free(&files);
    chdir(orig);
    free(orig);
}

TEST(collect_files_nonexistent_path_returns_error) {
    PathList files;
    path_list_init(&files);
    ASSERT_INT_EQ(collect_files("/tmp/___no_such_path___", &files), -1);
    path_list_free(&files);
}

/* ==========================================================
 * path_is_ignored (unit-level)
 * ========================================================== */

TEST(path_is_ignored_minit_dot_dir) {
    ASSERT_TRUE(path_is_ignored(".minit"));
    ASSERT_TRUE(path_is_ignored(".minit/HEAD"));
    ASSERT_TRUE(path_is_ignored(".minit/objects/ab/cdef"));
}

TEST(path_is_ignored_minitignore_file_itself) {
    ASSERT_FALSE(path_is_ignored(".minitignore"));
}

/* ---- suite ---- */

SUITE(fs) {
    /* PathList pure data structure */
    RUN_TEST(path_list_init_sets_empty_state);
    RUN_TEST(path_list_free_reinitialises);
    RUN_TEST(path_list_push_unique_adds_item);
    RUN_TEST(path_list_push_unique_no_duplicates);
    RUN_TEST(path_list_push_unique_multiple);
    RUN_TEST(path_list_contains_true_when_present);
    RUN_TEST(path_list_contains_false_when_absent);
    RUN_TEST(path_list_contains_empty_list);

    /* file stats */
    RUN_TEST(file_size_bytes_regular_file);
    RUN_TEST(file_size_bytes_nonexistent_returns_zero);
    RUN_TEST(file_mtime_seconds_returns_nonzero_for_existing_file);
    RUN_TEST(file_hash_fnv1a_is_deterministic);
    RUN_TEST(file_hash_fnv1a_differs_for_different_content);
    RUN_TEST(file_hash_fnv1a_nonexistent_returns_zero);

    /* collect_files */
    RUN_TEST(collect_files_single_file);
    RUN_TEST(collect_files_directory);
    RUN_TEST(collect_files_skips_minit_directory);
    RUN_TEST(collect_files_ignores_minitignore_patterns);
    RUN_TEST(collect_files_skips_dot_minitignore_itself_not_ignored);
    RUN_TEST(collect_files_nonexistent_path_returns_error);

    /* path_is_ignored */
    RUN_TEST(path_is_ignored_minit_dot_dir);
    RUN_TEST(path_is_ignored_minitignore_file_itself);
}

int main(void) {
    g_tests_run = 0;
    g_tests_passed = 0;
    g_tests_failed = 0;
    RUN_SUITE(fs);
    return test_summary();
}
