#include <stdio.h>
#include <string.h>

#include "commands.h"

static void print_usage(void) {
    printf("Usage:\n");
    printf("  minit init\n");
    printf("  minit add <path...>\n");
    printf("  minit status\n");
    printf("  minit commit -m <message>\n");
    printf("  minit log\n");
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    if (strcmp(argv[1], "init") == 0) {
        return cmd_init();
    }

    if (strcmp(argv[1], "add") == 0) {
        return cmd_add(argc - 2, argv + 2);
    }

    if (strcmp(argv[1], "status") == 0) {
        return cmd_status();
    }

    if (strcmp(argv[1], "commit") == 0) {
        return cmd_commit(argc - 2, argv + 2);
    }

    if (strcmp(argv[1], "log") == 0) {
        return cmd_log();
    }

    print_usage();
    return 1;
}

