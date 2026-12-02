#include "commands.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_pid(const char *arg, DWORD *out_pid) {
    if (arg == NULL || *arg == '\0') {
        return false;
    }
    char *end = NULL;
    unsigned long val = strtoul(arg, &end, 10);
    if (*end != '\0' || val == 0) {
        return false;
    }
    *out_pid = (DWORD)val;
    return true;
}

static int find_process_index(const ProcessList *list, DWORD pid) {
    for (int i = 0; i < list->count; i++) {
        if (list->items[i].pid == pid) {
            return i;
        }
    }
    return -1;
}

static void cmd_help(void) {
    printf("\n  WELCOME TO MY SHELL\n\n");
    printf("myShell supports the following commands:\n");
    printf("  help            : Print this help\n");
    printf("  exit            : Exit myShell (and kill all background processes)\n");
    printf("  cd [dir]        : Change current directory (or print current directory)\n");
    printf("  dir [dir]       : List the contents of the directory\n");
    printf("  cls             : Clear the screen\n");
    printf("  date            : Display the current local date\n");
    printf("  time            : Display the current local time\n");
    printf("  path [new_path] : View or set the PATH environment variable\n");
    printf("  addpath <dir>   : Add a directory to the PATH environment variable\n");
    printf("  list            : List all child processes (PID, Cmd name, Status)\n");
    printf("  stop <pid>      : Suspend (pause) a background process\n");
    printf("  resume <pid>    : Resume a stopped background process\n");
    printf("  kill <pid>      : Terminate a background process\n");
    printf("  <cmd> [&]       : Execute <cmd> or *.bat file (& for background mode)\n");
}

static void cmd_list(ProcessList *list) {
    platform_refresh_processes(list);
    if (list->count == 0) {
        printf("No active child processes.\n");
        return;
    }

    printf("%-10s %-24s Status\n", "PID", "Cmd name");
    printf("----------------------------------------------\n");
    for (int i = 0; i < list->count; i++) {
        const TrackedProcess *tp = &list->items[i];
        const char *status_str = (tp->status == PROC_RUNNING) ? "Running" : "Stopped";
        printf("%-10lu %-24s %s\n", (unsigned long)tp->pid, tp->cmd_name, status_str);
    }
}

static void cmd_kill(const Tokens *tokens, ProcessList *list) {
    platform_refresh_processes(list);
    DWORD pid = 0;
    if (tokens->count != 2 || !parse_pid(tokens->items[1], &pid)) {
        printf("Usage: kill <pid>\n");
        return;
    }

    int idx = find_process_index(list, pid);
    if (idx < 0) {
        printf("Process %lu not found in shell process list.\n", (unsigned long)pid);
        return;
    }

    if (platform_terminate_process(pid)) {
        CloseHandle(list->items[idx].handle);
        for (int i = idx; i < list->count - 1; i++) {
            list->items[i] = list->items[i + 1];
        }
        list->count--;
        printf("Killed process %lu.\n", (unsigned long)pid);
    }
}

static void cmd_stop(const Tokens *tokens, ProcessList *list) {
    platform_refresh_processes(list);
    DWORD pid = 0;
    if (tokens->count != 2 || !parse_pid(tokens->items[1], &pid)) {
        printf("Usage: stop <pid>\n");
        return;
    }

    int idx = find_process_index(list, pid);
    if (idx < 0) {
        printf("Process %lu not found in shell process list.\n", (unsigned long)pid);
        return;
    }

    if (list->items[idx].status == PROC_STOPPED) {
        printf("Process %lu is already stopped.\n", (unsigned long)pid);
        return;
    }

    if (platform_suspend_process(pid)) {
        list->items[idx].status = PROC_STOPPED;
        printf("Stopped process %lu.\n", (unsigned long)pid);
    }
}

static void cmd_resume(const Tokens *tokens, ProcessList *list) {
    platform_refresh_processes(list);
    DWORD pid = 0;
    if (tokens->count != 2 || !parse_pid(tokens->items[1], &pid)) {
        printf("Usage: resume <pid>\n");
        return;
    }

    int idx = find_process_index(list, pid);
    if (idx < 0) {
        printf("Process %lu not found in shell process list.\n", (unsigned long)pid);
        return;
    }

    if (list->items[idx].status == PROC_RUNNING) {
        printf("Process %lu is already running.\n", (unsigned long)pid);
        return;
    }

    if (platform_resume_process(pid)) {
        list->items[idx].status = PROC_RUNNING;
        printf("Resumed process %lu.\n", (unsigned long)pid);
    }
}

static void cmd_cd(const Tokens *tokens) {
    if (tokens->count == 1) {
        platform_print_cwd();
        return;
    }
    if (tokens->count > 2) {
        printf("Too many arguments\n");
        return;
    }
    if (strcmp(tokens->items[1], "~") == 0) {
        char home[MAX_PATH];
        DWORD len = GetEnvironmentVariableA("USERPROFILE", home, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            platform_change_directory(home);
        } else {
            printf("No home dir found\n");
        }
        return;
    }
    platform_change_directory(tokens->items[1]);
}

bool try_run_builtin(const Tokens *tokens, ProcessList *processes, bool *should_exit) {
    const char *cmd = tokens->items[0];
    *should_exit = false;

    if (_stricmp(cmd, "exit") == 0) {
        platform_kill_all_background(processes);
        *should_exit = true;
        return true;
    }
    if (_stricmp(cmd, "help") == 0) {
        cmd_help();
        return true;
    }
    if (_stricmp(cmd, "list") == 0) {
        cmd_list(processes);
        return true;
    }
    if (_stricmp(cmd, "kill") == 0) {
        cmd_kill(tokens, processes);
        return true;
    }
    if (_stricmp(cmd, "stop") == 0) {
        cmd_stop(tokens, processes);
        return true;
    }
    if (_stricmp(cmd, "resume") == 0) {
        cmd_resume(tokens, processes);
        return true;
    }
    if (_stricmp(cmd, "cd") == 0) {
        cmd_cd(tokens);
        return true;
    }
    if (_stricmp(cmd, "dir") == 0) {
        if (tokens->count > 2) {
            printf("Usage: dir [path]\n");
        } else {
            platform_list_dir(tokens->count == 2 ? tokens->items[1] : ".");
        }
        return true;
    }
    if (_stricmp(cmd, "cls") == 0 || _stricmp(cmd, "clear") == 0) {
        platform_clear_screen();
        return true;
    }
    if (_stricmp(cmd, "date") == 0) {
        platform_print_date();
        return true;
    }
    if (_stricmp(cmd, "time") == 0) {
        platform_print_time();
        return true;
    }
    if (_stricmp(cmd, "path") == 0) {
        platform_view_or_set_path(&tokens->items[1], tokens->count - 1);
        return true;
    }
    if (_stricmp(cmd, "addpath") == 0) {
        if (tokens->count != 2) {
            printf("Usage: addpath <directory>\n");
        } else {
            platform_add_path(tokens->items[1]);
        }
        return true;
    }

    return false;
}
