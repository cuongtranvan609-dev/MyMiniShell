#include "shell.h"
#include "commands.h"
#include "platform.h"
#include "tokenizer.h"

#include <errno.h>
#include <io.h>
#include <stdio.h>
#include <string.h>

static void print_prompt(void) {
    printf("myShell\\>");
    fflush(stdout);
}

void shell_run(void) {
    ProcessList processes;
    platform_init_console(&processes);

    printf("WELCOME TO MY SHELL (type \"help\" for commands)\n");

    char line[MAX_LINE_LEN];
    bool is_tty = _isatty(_fileno(stdin)) != 0;
    bool print_next_prompt = true;

    for (;;) {
        if (print_next_prompt) {
            print_prompt();
        }
        print_next_prompt = true;

        if (fgets(line, sizeof(line), stdin) == NULL) {
            if (platform_consume_ctrl_c_flag()) {
                clearerr(stdin);
                print_next_prompt = false;
                continue;
            }
            if (is_tty && (errno == EINTR || GetLastError() == ERROR_OPERATION_ABORTED)) {
                clearerr(stdin);
                continue;
            }
            printf("\n");
            platform_kill_all_background(&processes);
            break;
        }

        /* Discard remainder of overly long line if no newline was read. */
        size_t len = strlen(line);
        if (len == sizeof(line) - 1 && line[len - 1] != '\n') {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
            }
        }

        Tokens tokens;
        TokenResult res = tokenize_line(line, &tokens);
        if (res == TOKEN_EMPTY) {
            continue;
        }
        if (res == TOKEN_UNMATCHED_QUOTE) {
            printf("Unmatched \"\n");
            continue;
        }
        if (res == TOKEN_TOO_MANY) {
            printf("Too many arguments (max %d)\n", MAX_TOKENS);
            continue;
        }

        bool should_exit = false;
        if (try_run_builtin(&tokens, &processes, &should_exit)) {
            if (should_exit) {
                break;
            }
            continue;
        }

        platform_spawn_process(tokens.items[0], &tokens.items[1],
                               tokens.count - 1, tokens.is_background, &processes);
    }

    platform_cleanup_console();
}
