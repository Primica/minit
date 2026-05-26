cmake_minimum_required(VERSION 3.10.0)
project(minit VERSION 0.1.0 LANGUAGES C)
set(CMAKE_BUILD_TYPE Release)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ---- minit executable ----

file(GLOB_RECURSE SOURCES "src/*.c")
add_executable(minit ${SOURCES})

# ---- tests ----

include(CTest)
enable_testing()

# Each test is a standalone executable that includes the unit-under-test
# sources directly so we can test internal functions.

function(add_minit_test TEST_NAME)
    set(EXTRA_SRCS ${ARGN})
    add_executable(${TEST_NAME} "tests/${TEST_NAME}.c" ${EXTRA_SRCS})
    target_include_directories(${TEST_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/tests
    )
    target_compile_definitions(${TEST_NAME} PRIVATE MINIT_TEST_BUILD)
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endfunction()

# test_sha1         — pure SHA-1 unit tests (no FS)
add_minit_test(test_sha1       src/sha1.c)

# test_fs           — PathList, file stats, collect_files, ignore rules
add_minit_test(test_fs         src/fs.c)

# test_index        — Index data structure + serialisation
add_minit_test(test_index      src/index.c)

# test_object_store — Blob/tree/commit write & read
add_minit_test(test_object_store src/object_store.c src/sha1.c)

# test_commands     — Full integration: init, add, status, commit, log
add_minit_test(test_commands   src/commands.c src/fs.c src/index.c src/object_store.c src/sha1.c)
