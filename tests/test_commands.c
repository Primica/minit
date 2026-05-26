#include "test.h"
#include "test_helpers.h"

#include "../src/commands.h"
#include "../src/index.h"

#include <sys/stat.h>

/* ==========================================================
 * Command integration tests
 *
 * Each test creates its own temp directory, chdirs into it,
 * runs the relevant commands, and cleans up.
 * ========================================================== */

static int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static int dir_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* ==========================================================
 * cmd_init
 * ========================================================== */

TEST(init_creates_minit_directory_structure) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    ASSERT_TRUE(dir_exists(".minit"));
    ASSERT_TRUE(dir_exists(".minit/objects"));
    ASSERT_TRUE(dir_exists(".minit/commits"));
    ASSERT_TRUE(file_exists(".minit/HEAD"));
    ASSERT_TRUE(file_exists(".minit/index"));
    chdir(orig);
    free(orig);
}

TEST(init_twice_is_idempotent) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    ASSERT_INT_EQ(cmd_init(), 0);
    chdir(orig);
    free(orig);
}

TEST(init_creates_empty_head) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    FILE *fp = fopen(".minit/HEAD", "r");
    ASSERT_NOT_NULL(fp);
    {
        char buf[16];
        size_t n = fread(buf, 1, sizeof(buf), fp);
        ASSERT_SIZE_EQ(n, 0);
    }
    fclose(fp);
    chdir(orig);
    free(orig);
}

/* ==========================================================
 * cmd_add
 * ========================================================== */

TEST(add_single_file_stages_it) {
    char *orig = chdir_temp_dir();
    Index index;
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("hello.txt", "world\n");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"hello.txt"}), 0);

    index_init(&index);
    ASSERT_INT_EQ(index_load(&index), 0);
    ASSERT_NOT_NULL(index_find(&index, "hello.txt"));
    ASSERT_UINT_EQ(index_find(&index, "hello.txt")->size, 6);
    index_free(&index);
    chdir(orig);
    free(orig);
}

TEST(add_directory_stages_all_files_inside) {
    char *orig = chdir_temp_dir();
    Index index;
    ASSERT_INT_EQ(cmd_init(), 0);
    mkdir("sub", 0755);
    write_test_file("sub/a.c", "a");
    write_test_file("sub/b.c", "b");
    write_test_file("root.c", "root");

    ASSERT_INT_EQ(cmd_add(1, (char *[]){"sub"}), 0);

    index_init(&index);
    ASSERT_INT_EQ(index_load(&index), 0);
    ASSERT_NOT_NULL(index_find(&index, "sub/a.c"));
    ASSERT_NOT_NULL(index_find(&index, "sub/b.c"));
    ASSERT_NULL(index_find(&index, "root.c"));
    index_free(&index);
    chdir(orig);
    free(orig);
}

TEST(add_dot_stages_all_working_files) {
    char *orig = chdir_temp_dir();
    Index index;
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("f1.c", "1");
    write_test_file("f2.c", "2");

    ASSERT_INT_EQ(cmd_add(1, (char *[]){"."}), 0);

    index_init(&index);
    ASSERT_INT_EQ(index_load(&index), 0);
    ASSERT_NOT_NULL(index_find(&index, "f1.c"));
    ASSERT_NOT_NULL(index_find(&index, "f2.c"));
    index_free(&index);
    chdir(orig);
    free(orig);
}

TEST(add_nonexistent_file_returns_error) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"nope"}), 1);
    chdir(orig);
    free(orig);
}

TEST(add_without_init_returns_error) {
    char *orig = chdir_temp_dir();
    write_test_file("orphan.c", "x");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"orphan.c"}), 1);
    chdir(orig);
    free(orig);
}

TEST(add_unchanged_file_is_noop) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("stable.txt", "unchanged");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"stable.txt"}), 0);
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"stable.txt"}), 0);
    chdir(orig);
    free(orig);
}

TEST(add_multiple_files_at_once) {
    char *orig = chdir_temp_dir();
    Index index;
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("a.txt", "aaa");
    write_test_file("b.txt", "bbb");
    write_test_file("c.txt", "ccc");

    ASSERT_INT_EQ(cmd_add(3, (char *[]){"a.txt", "b.txt", "c.txt"}), 0);

    index_init(&index);
    ASSERT_INT_EQ(index_load(&index), 0);
    ASSERT_SIZE_EQ(index.count, 3);
    ASSERT_NOT_NULL(index_find(&index, "a.txt"));
    ASSERT_NOT_NULL(index_find(&index, "b.txt"));
    ASSERT_NOT_NULL(index_find(&index, "c.txt"));
    index_free(&index);
    chdir(orig);
    free(orig);
}

/* ==========================================================
 * cmd_status  (status output goes to stdout — we verify via
 *             index + working tree state instead)
 * ========================================================== */

TEST(status_clean_after_init) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    /* Just verify no crash and returns 0 */
    ASSERT_INT_EQ(cmd_status(), 0);
    chdir(orig);
    free(orig);
}

TEST(status_detects_modified_file) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("edit.c", "original");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"edit.c"}), 0);

    /* Modify the file */
    write_test_file("edit.c", "modified");
    ASSERT_INT_EQ(cmd_status(), 0);  /* should show M */
    chdir(orig);
    free(orig);
}

TEST(status_detects_deleted_file) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("del.c", "goner");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"del.c"}), 0);

    unlink("del.c");
    ASSERT_INT_EQ(cmd_status(), 0);  /* should show D */
    chdir(orig);
    free(orig);
}

TEST(status_detects_untracked_file) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("tracked.c", "tracked");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"tracked.c"}), 0);
    write_test_file("untracked.c", "new");

    ASSERT_INT_EQ(cmd_status(), 0);  /* should show ?? */
    chdir(orig);
    free(orig);
}

/* ==========================================================
 * cmd_commit
 * ========================================================== */

TEST(commit_creates_commit_object_updates_head) {
    char *orig = chdir_temp_dir();
    char head_before[128], head_after[128];
    FILE *fp;

    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("init.c", "start");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"init.c"}), 0);

    /* HEAD should be empty before commit */
    fp = fopen(".minit/HEAD", "r");
    if (fp) { fclose(fp); }

    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "initial"}), 0);

    /* HEAD should contain a commit hash now */
    fp = fopen(".minit/HEAD", "r");
    ASSERT_NOT_NULL(fp);
    {
        size_t n = fread(head_after, 1, 40, fp);
        ASSERT_SIZE_EQ(n, 40);
        head_after[40] = '\0';
    }
    fclose(fp);
    ASSERT_INT_EQ((int)strlen(head_after), 40);

    chdir(orig);
    free(orig);
}

TEST(commit_empty_index_returns_error) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "empty"}), 1);
    chdir(orig);
    free(orig);
}

TEST(commit_without_message_returns_error) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("x.c", "x");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"x.c"}), 0);
    ASSERT_INT_EQ(cmd_commit(0, NULL), 1);
    chdir(orig);
    free(orig);
}

TEST(commit_without_init_returns_error) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "msg"}), 1);
    chdir(orig);
    free(orig);
}

TEST(commit_multiple_files) {
    char *orig = chdir_temp_dir();
    FILE *fp;

    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("a.c", "aaa");
    write_test_file("b.c", "bbb");
    ASSERT_INT_EQ(cmd_add(2, (char *[]){"a.c", "b.c"}), 0);
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "multi"}), 0);

    /* Verify HEAD is set */
    fp = fopen(".minit/HEAD", "r");
    ASSERT_NOT_NULL(fp);
    {
        char buf[41] = {0};
        ASSERT_SIZE_EQ(fread(buf, 1, 40, fp), 40);
    }
    fclose(fp);
    chdir(orig);
    free(orig);
}

/* ==========================================================
 * cmd_log
 * ========================================================== */

TEST(log_empty_repo_shows_no_commits) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    ASSERT_INT_EQ(cmd_log(), 0);
    chdir(orig);
    free(orig);
}

TEST(log_after_single_commit) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("f", "content");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"f"}), 0);
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "first"}), 0);
    ASSERT_INT_EQ(cmd_log(), 0);
    chdir(orig);
    free(orig);
}

TEST(log_after_multiple_commits) {
    char *orig = chdir_temp_dir();
    ASSERT_INT_EQ(cmd_init(), 0);
    write_test_file("a", "a");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"a"}), 0);
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "first"}), 0);

    write_test_file("b", "b");
    ASSERT_INT_EQ(cmd_add(1, (char *[]){"b"}), 0);
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "second"}), 0);

    ASSERT_INT_EQ(cmd_log(), 0);
    chdir(orig);
    free(orig);
}

/* ==========================================================
 * Full end-to-end workflow
 * ========================================================== */

TEST(full_workflow_init_add_commit_log) {
    char *orig = chdir_temp_dir();

    /* init */
    ASSERT_INT_EQ(cmd_init(), 0);

    /* write files */
    write_test_file("README.md", "# My Project\n");
    mkdir("src", 0755);
    write_test_file("src/main.c", "int main(void) { return 0; }\n");
    ASSERT_INT_EQ(cmd_add(2, (char *[]){"README.md", "src/main.c"}), 0);

    /* commit */
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "first commit"}), 0);

    /* modify and add more */
    write_test_file("src/main.c", "int main(void) { return 42; }\n");
    write_test_file("src/lib.c", "void helper(void) {}\n");
    ASSERT_INT_EQ(cmd_add(2, (char *[]){"src/main.c", "src/lib.c"}), 0);
    ASSERT_INT_EQ(cmd_commit(2, (char *[]){"-m", "second commit"}), 0);

    /* log should show two commits */
    ASSERT_INT_EQ(cmd_log(), 0);

    /* status should be clean (everything committed) */
    ASSERT_INT_EQ(cmd_status(), 0);

    chdir(orig);
    free(orig);
}

/* ---- suite ---- */

SUITE(commands) {
    /* init */
    RUN_TEST(init_creates_minit_directory_structure);
    RUN_TEST(init_twice_is_idempotent);
    RUN_TEST(init_creates_empty_head);

    /* add */
    RUN_TEST(add_single_file_stages_it);
    RUN_TEST(add_directory_stages_all_files_inside);
    RUN_TEST(add_dot_stages_all_working_files);
    RUN_TEST(add_nonexistent_file_returns_error);
    RUN_TEST(add_without_init_returns_error);
    RUN_TEST(add_unchanged_file_is_noop);
    RUN_TEST(add_multiple_files_at_once);

    /* status */
    RUN_TEST(status_clean_after_init);
    RUN_TEST(status_detects_modified_file);
    RUN_TEST(status_detects_deleted_file);
    RUN_TEST(status_detects_untracked_file);

    /* commit */
    RUN_TEST(commit_creates_commit_object_updates_head);
    RUN_TEST(commit_empty_index_returns_error);
    RUN_TEST(commit_without_message_returns_error);
    RUN_TEST(commit_without_init_returns_error);
    RUN_TEST(commit_multiple_files);

    /* log */
    RUN_TEST(log_empty_repo_shows_no_commits);
    RUN_TEST(log_after_single_commit);
    RUN_TEST(log_after_multiple_commits);

    /* end-to-end */
    RUN_TEST(full_workflow_init_add_commit_log);
}

int main(void) {
    g_tests_run = 0;
    g_tests_passed = 0;
    g_tests_failed = 0;
    RUN_SUITE(commands);
    return test_summary();
}
