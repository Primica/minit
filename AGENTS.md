# minit — A minimal Git implementation in C

## Quick start

```bash
# Build
mkdir -p build && cd build && cmake .. && make

# Run all tests
cd build && ctest --output-on-failure

# Run a single test directly
./build/test_sha1

# Run minit itself
./build/minit init
```

## Project structure

```
CMakeLists.txt          # CMake 3.10+, C11, Release build type
.minitignore            # Ignore rules used by minit at runtime
.gitignore              # Used by git for this repo
tracked.txt             # Example tracked file (contains just "yz")

src/
  main.c                # CLI entry point (dispatch table)
  commands.c/h          # Command implementations (init, add, status, commit, log)
  fs.c/h                # Filesystem: PathList, file scanning, ignore rules, FNV-1a hash
  index.c/h             # Index data structure + binary serialisation (.minit/index)
  object_store.c/h      # Content-addressable object store (.minit/objects/XX/YYY...)
  sha1.c/h              # Self-contained SHA-1 implementation (FIPS 180-1)

tests/
  test.h                # Custom test framework (setjmp/longjmp-based abort)
  test_helpers.h        # Test utilities: write_test_file, rmtree, chdir_temp_dir
  test_sha1.c           # Pure SHA-1 unit tests (no FS dependency)
  test_fs.c             # PathList, file stats, collect_files, ignore rules
  test_index.c          # Index data structure + binary serialisation round-trips
  test_object_store.c   # Blob/tree/commit write & read
  test_commands.c       # Full integration: init → add → status → commit → log
```

## Architecture

```
main.c
  └─ commands.c  ──────  index.c ────  index.h  (.minit/index, binary "MIDX" format)
      │                 object_store.c ─  sha1.c     (.minit/objects/XX/<rest>)
      │                 fs.c            (collect_files, ignore rules, FNV-1a)
      │
      └─ .minit/        # Repository data directory
            HEAD        # Current commit hash (empty or 40-char hex)
            index       # Binary staging area
            objects/    # Content-addressable objects (XX/<40-char-oid>)
            commits/    # Commit snapshots
            commits.log # Append-only log: "<oid> <message>"
```

### Key design decisions

- **Object store** uses Git-like content-addressable storage: objects stored at `.minit/objects/XX/<rest>` where `XX` + `<rest>` = 40-char SHA-1 hex. Objects are stored as `"type <length>\0<payload>"` (no compression).
- **Index** uses custom binary format (magic `MIDX`), not Git's index format.
- **Tree objects** are simple text: `"100644 blob <oid>\t<path>\n"` per entry (not Git's binary tree format).
- **Commit objects** follow Git-like format: `tree <oid>\n[parent <oid>\n]author ...\ncommitter ...\n\n<message>\n`.
- **Ignore rules** are read from `.minitignore` with basic glob support (`*` prefix for suffix match, `/` suffix for directory-only match).
- **Color output** uses raw ANSI escape codes (`\x1b[...`) — no terminfo/ncurses.

## Commands (CLI)

| Command | Signature |
|---------|-----------|
| `init` | `minit init` |
| `add` | `minit add <path...>` |
| `status` | `minit status` |
| `commit` | `minit commit -m <message>` |
| `log` | `minit log` |

## Testing

### Test framework

Custom lightweight framework in `test.h` based on `setjmp`/`longjmp`:

```c
TEST(my_test) {
    ASSERT_INT_EQ(a, b);
    ASSERT_STR_EQ(a, b);
    ASSERT_NULL(ptr);
    ASSERT_NOT_NULL(ptr);
    ASSERT_TRUE(cond);
    ASSERT_FALSE(cond);
    ASSERT_SIZE_EQ(a, b);
    ASSERT_UINT_EQ(a, b);
}
SUITE(my_suite) {
    RUN_TEST(my_test);
}
int main(void) {
    g_tests_run = g_tests_passed = g_tests_failed = 0;
    RUN_SUITE(my_suite);
    return test_summary();  // returns 1 if any test failed
}
```

### Testing patterns

- **Unit-under-test included directly**: Test `.c` files `#include "../src/foo.c"` to test internal (static) functions.
- **`MINIT_TEST_BUILD`** defines test-only functions (e.g., `test_reset_ignore_rules()` in `fs.c`) guarded by `#if defined(MINIT_TEST_BUILD)`.
- **`test_helpers.h`** provides `write_test_file()`, `rmtree()`, `create_temp_dir()`, `chdir_temp_dir()` — the latter creates a `/tmp/minit_test_XXXXXX` dir, chdirs into it, and returns the original cwd for cleanup.
- **No test fixtures/teardown**: Each test manually calls `chdir_temp_dir()` + `chdir(orig) + free(orig)`.
- **`test_commands` is the integration test** — it links all source files and tests end-to-end workflows.

### Key testing gotchas

- Tests using `collect_files` or ignore rules need `test_reset_ignore_rules()` before each test (because ignore rules are cached in a static global).
- Tests that write `.minitignore` must call `test_reset_ignore_rules()` before the file is created, then the next `collect_files()` call will re-read it.
- Tests always run in temp dirs to avoid polluting each other.
- `rmtree()` is used to clean up `.minit/` test environments.

## Code conventions

- **C11 standard** (CMake sets `CMAKE_C_STANDARD 11`).
- **Return values**: 0 = success, 1 = error (CLI commands follow Unix exit conventions). Internal functions return -1 on error.
- **Naming**: `module_function()` for public API, `static` for internals, `snake_case` throughout.
- **No struct typedefs** — types are used as `struct Foo` internally, typedef'd only in headers for external consumers.
- **Includes**: Source includes own header first, then project headers, then standard libraries.
- **Error handling**: Functions return `-1` on failure, callers check and propagate. `perror()` used for syscall failures.
- **String copy**: `strncpy(..., 40)` + manual null-termination pattern for OID fields.
- **Dynamic arrays**: Custom doubling-growth pattern (`capacity == 0 ? 16 : capacity * 2`), manual `realloc` with temp pointer.

## Gotchas & non-obvious patterns

1. **No separate library build**: The CMakeLists.txt builds `minit` executable directly from all `src/*.c`. Test executables `#include` the source `.c` files directly. There is no static/shared library target.
2. **`tracked.txt`** in the repo root is a data file used by minit (contains `yz`). Not a test artifact or config.
3. **`keep.tmp`** was in the initial import but was removed — `*.tmp` is in `.minitignore`.
4. **Index binary format**: Magic `MIDX` (4 bytes), version `uint32_t` (currently 2), count `uint32_t`, then entries: `uint16_t path_len`, path bytes, `uint64_t size`, `uint64_t mtime`, `uint64_t hash`, `[40]char blob_oid`.
5. **Object storage format**: `"<type> <length>\0<payload>"` — no zlib/gzip compression (unlike real Git).
6. **Commit OIDs are stored in `.minit/HEAD`** without a trailing newline (the `read_head` function strips trailing newlines).
7. **`cmd_add` removes entries** for paths that don't exist on disk (`lstat` fails), treating them as staged deletions.
8. **The `add` command with `"."` scans the whole working tree** via `collect_files(".", ...)`, while specific paths restrict scanning.
9. **Color constants** in `commands.c` are defined as raw `\x1b[...` escapes (no terminfo dependency).
10. **`test_reset_ignore_rules()`** is only available when `MINIT_TEST_BUILD` is defined — not callable from production code.
