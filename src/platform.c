#include "platform.h"
#include "tokenizer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tlhelp32.h>

static CRITICAL_SECTION g_fg_lock;
static HANDLE g_fg_handle = NULL;
static DWORD g_fg_pid = 0;
static volatile LONG g_ctrl_c_at_prompt = 0;

static void print_win32_error(const char *prefix) {
    DWORD err = GetLastError();
    char buf[512];
    DWORD len = FormatMessageA(
        FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        buf, sizeof(buf), NULL);
    if (len > 0) {
        while (len > 0 && (buf[len - 1] == '\r' || buf[len - 1] == '\n')) {
            buf[--len] = '\0';
        }
        printf("%s: %s\n", prefix, buf);
    } else {
        printf("%s (error %lu)\n", prefix, err);
    }
}

static BOOL WINAPI console_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type != CTRL_C_EVENT && ctrl_type != CTRL_BREAK_EVENT) {
        return FALSE;
    }

    EnterCriticalSection(&g_fg_lock);
    if (g_fg_handle != NULL && g_fg_pid != 0) {
        TerminateProcess(g_fg_handle, 1);
        printf("^C\n");
        fflush(stdout);
    } else {
        InterlockedExchange(&g_ctrl_c_at_prompt, 1);
        printf("\nmyShell\\>");
        fflush(stdout);
    }
    LeaveCriticalSection(&g_fg_lock);
    return TRUE;
}

void platform_init_console(ProcessList *list) {
    memset(list, 0, sizeof(*list));
    InitializeCriticalSection(&g_fg_lock);
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);
}

void platform_cleanup_console(void) {
    SetConsoleCtrlHandler(console_ctrl_handler, FALSE);
    DeleteCriticalSection(&g_fg_lock);
}

bool platform_consume_ctrl_c_flag(void) {
    return InterlockedExchange(&g_ctrl_c_at_prompt, 0) != 0;
}

static bool has_extension_ci(const char *path, const char *ext) {
    const char *dot = strrchr(path, '.');
    if (dot == NULL) {
        return false;
    }
    return _stricmp(dot, ext) == 0;
}

static bool file_exists(const char *path) {
    DWORD attrs = GetFileAttributesA(path);
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static bool resolve_batch_file(const char *cmd, char *out_path, size_t out_size) {
    if (has_extension_ci(cmd, ".bat") || has_extension_ci(cmd, ".cmd")) {
        snprintf(out_path, out_size, "%s", cmd);
        return true;
    }

    /* If cmd has an explicit extension (e.g. .exe), let CreateProcess handle it directly. */
    const char *slash = strrchr(cmd, '\\');
    const char *fslash = strrchr(cmd, '/');
    const char *base = (slash > fslash) ? slash : fslash;
    const char *dot = strrchr(cmd, '.');
    if (dot != NULL && (base == NULL || dot > base)) {
        return false;
    }

    const char *exts[] = { ".bat", ".cmd" };
    for (int i = 0; i < 2; i++) {
        char candidate[MAX_PATH];
        snprintf(candidate, sizeof(candidate), "%s%s", cmd, exts[i]);
        if (file_exists(candidate)) {
            snprintf(out_path, out_size, "%s", candidate);
            return true;
        }
    }

    char exe_found[MAX_PATH];
    if (SearchPathA(NULL, cmd, ".exe", MAX_PATH, exe_found, NULL) > 0) {
        return false;
    }

    for (int i = 0; i < 2; i++) {
        if (SearchPathA(NULL, cmd, exts[i], (DWORD)out_size, out_path, NULL) > 0) {
            return true;
        }
    }

    return false;
}

bool platform_spawn_process(const char *cmd, char *const args[], int arg_count,
                            bool is_background, ProcessList *list) {
    char cmd_line[MAX_LINE_LEN * 2];
    char bat_path[MAX_PATH];

    if (resolve_batch_file(cmd, bat_path, sizeof(bat_path))) {
        char *cmd_args[MAX_TOKENS + 2];
        cmd_args[0] = "/C";
        cmd_args[1] = bat_path;
        for (int i = 0; i < arg_count && i < MAX_TOKENS; i++) {
            cmd_args[i + 2] = args[i];
        }
        build_command_line("cmd.exe", cmd_args, arg_count + 2, cmd_line, sizeof(cmd_line));
    } else {
        build_command_line(cmd, args, arg_count, cmd_line, sizeof(cmd_line));
    }

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);

    HANDLE nul_handle = INVALID_HANDLE_VALUE;
    DWORD creation_flags = 0;
    BOOL inherit_handles = FALSE;

    if (is_background) {
        creation_flags = CREATE_NEW_PROCESS_GROUP;
        SECURITY_ATTRIBUTES sa;
        sa.nLength = sizeof(sa);
        sa.lpSecurityDescriptor = NULL;
        sa.bInheritHandle = TRUE;
        nul_handle = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (nul_handle != INVALID_HANDLE_VALUE) {
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = nul_handle;
            si.hStdOutput = nul_handle;
            si.hStdError = nul_handle;
            inherit_handles = TRUE;
        }
    }

    BOOL ok = CreateProcessA(
        NULL,
        cmd_line,
        NULL,
        NULL,
        inherit_handles,
        creation_flags,
        NULL,
        NULL,
        &si,
        &pi
    );

    if (nul_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(nul_handle);
    }

    if (!ok) {
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            printf("Bad command or file name...\n");
        } else {
            print_win32_error("Failed to start process");
        }
        return false;
    }

    CloseHandle(pi.hThread);

    if (!is_background) {
        EnterCriticalSection(&g_fg_lock);
        g_fg_handle = pi.hProcess;
        g_fg_pid = pi.dwProcessId;
        LeaveCriticalSection(&g_fg_lock);

        WaitForSingleObject(pi.hProcess, INFINITE);

        EnterCriticalSection(&g_fg_lock);
        g_fg_handle = NULL;
        g_fg_pid = 0;
        LeaveCriticalSection(&g_fg_lock);

        CloseHandle(pi.hProcess);
    } else {
        if (list->count < MAX_PROCESSES) {
            TrackedProcess *tp = &list->items[list->count++];
            tp->pid = pi.dwProcessId;
            tp->handle = pi.hProcess;
            snprintf(tp->cmd_name, sizeof(tp->cmd_name), "%s", cmd);
            tp->status = PROC_RUNNING;
            tp->is_background = true;
            printf("[Started background process: PID %lu]\n", (unsigned long)pi.dwProcessId);
        } else {
            printf("Process table full; spawned PID %lu untracked.\n",
                   (unsigned long)pi.dwProcessId);
            CloseHandle(pi.hProcess);
        }
    }

    return true;
}

void platform_refresh_processes(ProcessList *list) {
    int write_idx = 0;
    for (int i = 0; i < list->count; i++) {
        TrackedProcess *tp = &list->items[i];
        DWORD wait_res = WaitForSingleObject(tp->handle, 0);
        if (wait_res == WAIT_OBJECT_0) {
            CloseHandle(tp->handle);
        } else {
            if (write_idx != i) {
                list->items[write_idx] = *tp;
            }
            write_idx++;
        }
    }
    list->count = write_idx;
}

bool platform_terminate_process(DWORD pid) {
    HANDLE h_proc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (h_proc == NULL) {
        print_win32_error("Cannot open process");
        return false;
    }
    BOOL ok = TerminateProcess(h_proc, 1);
    if (!ok) {
        print_win32_error("Failed to terminate process");
    }
    CloseHandle(h_proc);
    return ok != 0;
}

static bool for_each_thread_suspend_resume(DWORD pid, bool suspend) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        print_win32_error("CreateToolhelp32Snapshot failed");
        return false;
    }

    THREADENTRY32 te;
    te.dwSize = sizeof(THREADENTRY32);

    bool found = false;
    bool all_ok = true;
    if (Thread32First(snapshot, &te)) {
        do {
            if (te.th32OwnerProcessID == pid) {
                found = true;
                HANDLE h_thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                if (h_thread == NULL) {
                    print_win32_error("OpenThread failed");
                    all_ok = false;
                    break;
                }
                DWORD res = suspend ? SuspendThread(h_thread) : ResumeThread(h_thread);
                if (res == (DWORD)-1) {
                    print_win32_error(suspend ? "SuspendThread failed" : "ResumeThread failed");
                    CloseHandle(h_thread);
                    all_ok = false;
                    break;
                }
                CloseHandle(h_thread);
            }
        } while (Thread32Next(snapshot, &te));
    }

    CloseHandle(snapshot);
    if (!found) {
        printf("No active threads found for process %lu.\n", (unsigned long)pid);
        return false;
    }
    return all_ok;
}

bool platform_suspend_process(DWORD pid) {
    return for_each_thread_suspend_resume(pid, true);
}

bool platform_resume_process(DWORD pid) {
    return for_each_thread_suspend_resume(pid, false);
}

void platform_kill_all_background(ProcessList *list) {
    platform_refresh_processes(list);
    if (list->count == 0) {
        return;
    }
    printf("Sending kill signal to all child background processes...\n");
    for (int i = 0; i < list->count; i++) {
        TerminateProcess(list->items[i].handle, 1);
        CloseHandle(list->items[i].handle);
    }
    list->count = 0;
}

void platform_change_directory(const char *path) {
    if (!SetCurrentDirectoryA(path)) {
        print_win32_error("cd failed");
    }
}

void platform_print_cwd(void) {
    char buf[MAX_PATH];
    DWORD len = GetCurrentDirectoryA(MAX_PATH, buf);
    if (len > 0 && len < MAX_PATH) {
        printf("%s\n", buf);
    } else {
        print_win32_error("Failed to get current directory");
    }
}

void platform_list_dir(const char *path) {
    const char *target = (path != NULL && *path != '\0') ? path : ".";
    char full_path[MAX_PATH];
    if (GetFullPathNameA(target, MAX_PATH, full_path, NULL) == 0) {
        snprintf(full_path, sizeof(full_path), "%s", target);
    }

    char search_pattern[MAX_PATH + 4];
    size_t len = strlen(target);
    if (len > 0 && (target[len - 1] == '\\' || target[len - 1] == '/')) {
        snprintf(search_pattern, sizeof(search_pattern), "%s*", target);
    } else {
        snprintf(search_pattern, sizeof(search_pattern), "%s\\*", target);
    }

    WIN32_FIND_DATAA ffd;
    HANDLE h_find = FindFirstFileA(search_pattern, &ffd);
    if (h_find == INVALID_HANDLE_VALUE) {
        print_win32_error("dir failed");
        return;
    }

    printf(" Directory of %s\n\n", full_path);

    int file_count = 0;
    int dir_count = 0;
    do {
        if (strcmp(ffd.cFileName, ".") == 0 || strcmp(ffd.cFileName, "..") == 0) {
            continue;
        }
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            dir_count++;
            printf("  %-14s %s\n", "<DIR>", ffd.cFileName);
        } else {
            file_count++;
            unsigned long long size = ((unsigned long long)ffd.nFileSizeHigh << 32)
                                      | (unsigned long long)ffd.nFileSizeLow;
            printf("  %14llu %s\n", size, ffd.cFileName);
        }
    } while (FindNextFileA(h_find, &ffd));

    FindClose(h_find);
    printf("\n  %d File(s), %d Dir(s)\n", file_count, dir_count);
}

void platform_clear_screen(void) {
    HANDLE h_out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (h_out != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(h_out, &csbi)) {
        DWORD cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
        COORD home = { 0, 0 };
        DWORD written = 0;
        FillConsoleOutputCharacterA(h_out, ' ', cells, home, &written);
        FillConsoleOutputAttribute(h_out, csbi.wAttributes, cells, home, &written);
        SetConsoleCursorPosition(h_out, home);
    } else {
        system("cls");
    }
}

void platform_print_date(void) {
    static const char *DAYS[] = {
        "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
    };
    SYSTEMTIME st;
    GetLocalTime(&st);
    const char *day_name = (st.wDayOfWeek < 7) ? DAYS[st.wDayOfWeek] : "Unknown";
    printf("Current date: %s, %02u/%02u/%04u\n",
           day_name, st.wDay, st.wMonth, st.wYear);
}

void platform_print_time(void) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    printf("Current time: %02u:%02u:%02u\n", st.wHour, st.wMinute, st.wSecond);
}

void platform_view_or_set_path(char *const args[], int arg_count) {
    if (arg_count == 0) {
        DWORD needed = GetEnvironmentVariableA("PATH", NULL, 0);
        if (needed == 0) {
            printf("PATH is not set.\n");
            return;
        }
        char *buf = malloc(needed);
        if (buf == NULL) {
            printf("Out of memory.\n");
            return;
        }
        GetEnvironmentVariableA("PATH", buf, needed);
        char *ctx = NULL;
        char *part = strtok_s(buf, ";", &ctx);
        while (part != NULL) {
            printf("%s\n", part);
            part = strtok_s(NULL, ";", &ctx);
        }
        free(buf);
        return;
    }

    size_t total = 1;
    for (int i = 0; i < arg_count; i++) {
        total += strlen(args[i]) + 1;
    }
    char *new_path = malloc(total);
    if (new_path == NULL) {
        printf("Out of memory.\n");
        return;
    }
    new_path[0] = '\0';
    for (int i = 0; i < arg_count; i++) {
        if (i > 0) {
            strcat_s(new_path, total, ";");
        }
        strcat_s(new_path, total, args[i]);
    }
    if (SetEnvironmentVariableA("PATH", new_path)) {
        printf("PATH updated to: %s\n", new_path);
    } else {
        print_win32_error("Failed to update PATH");
    }
    free(new_path);
}

void platform_add_path(const char *dir) {
    DWORD needed = GetEnvironmentVariableA("PATH", NULL, 0);
    size_t dir_len = strlen(dir);
    size_t buf_size = (size_t)needed + dir_len + 4;
    char *buf = malloc(buf_size);
    if (buf == NULL) {
        printf("Out of memory.\n");
        return;
    }

    if (needed > 0) {
        GetEnvironmentVariableA("PATH", buf, needed);
        /* Check if already present (case-insensitive) */
        char *copy = _strdup(buf);
        if (copy != NULL) {
            char *ctx = NULL;
            char *part = strtok_s(copy, ";", &ctx);
            while (part != NULL) {
                if (_stricmp(part, dir) == 0) {
                    printf("'%s' is already in PATH.\n", dir);
                    free(copy);
                    free(buf);
                    return;
                }
                part = strtok_s(NULL, ";", &ctx);
            }
            free(copy);
        }
        if (buf[0] != '\0' && buf[strlen(buf) - 1] != ';') {
            strcat_s(buf, buf_size, ";");
        }
        strcat_s(buf, buf_size, dir);
    } else {
        snprintf(buf, buf_size, "%s", dir);
    }

    if (SetEnvironmentVariableA("PATH", buf)) {
        printf("Added '%s' to PATH.\n", dir);
    } else {
        print_win32_error("Failed to add to PATH");
    }
    free(buf);
}
