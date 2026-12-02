#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <windows.h>

#define MAX_PROCESSES 128

typedef enum {
    PROC_RUNNING = 0,
    PROC_STOPPED
} ProcessStatus;

typedef struct {
    DWORD pid;
    HANDLE handle;
    char cmd_name[260];
    ProcessStatus status;
    bool is_background;
} TrackedProcess;

typedef struct {
    TrackedProcess items[MAX_PROCESSES];
    int count;
} ProcessList;

void platform_init_console(ProcessList *list);
void platform_cleanup_console(void);
bool platform_consume_ctrl_c_flag(void);

bool platform_spawn_process(const char *cmd, char *const args[], int arg_count,
                            bool is_background, ProcessList *list);
void platform_refresh_processes(ProcessList *list);

bool platform_terminate_process(DWORD pid);
bool platform_suspend_process(DWORD pid);
bool platform_resume_process(DWORD pid);
void platform_kill_all_background(ProcessList *list);

void platform_change_directory(const char *path);
void platform_print_cwd(void);
void platform_list_dir(const char *path);
void platform_clear_screen(void);
void platform_print_date(void);
void platform_print_time(void);
void platform_view_or_set_path(char *const args[], int arg_count);
void platform_add_path(const char *dir);

#endif /* PLATFORM_H */
