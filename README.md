# MyMiniShell (`myShell`)

A simple Windows shell written in **C** using Win32 process management APIs for **Project 1: Tiny shell**.

## Features

- **Foreground & Background Execution (`CreateProcessA`)**:
  - Foreground mode waits for the child process (`WaitForSingleObject`).
  - Background mode (`<cmd> &` or `<cmd>&`) launches with `CREATE_NEW_PROCESS_GROUP` and returns immediately to the `myShell\>` prompt.
- **Process Management (Win32 API)**:
  - `list` — List tracked child processes (`PID`, `Cmd name`, `Status`: `Running` / `Stopped`).
  - `stop <pid>` — Suspend a background process (`CreateToolhelp32Snapshot` + `OpenThread` + `SuspendThread`).
  - `resume <pid>` — Resume a stopped background process (`ResumeThread`).
  - `kill <pid>` — Terminate a background process (`OpenProcess` + `TerminateProcess`).
  - `Ctrl+C` — Caught via `SetConsoleCtrlHandler` to terminate the active foreground process without exiting `myShell`.
- **Built-in Commands**:
  - `help`, `exit` (terminates all remaining background processes before exiting), `cd [dir]`, `dir [dir]`, `cls`, `date`, `time`, `path [new_path]`, `addpath <dir>`.
- **Batch File Support**:
  - Executes `*.bat` / `*.cmd` files via `cmd.exe /C`.

## Build & Run (Windows - MinGW-w64 / GCC)

```powershell
mingw32-make
.\myShell.exe
```

Or compile directly with `gcc`:

```powershell
gcc -std=c11 -Wall -Wextra -Werror -O2 src/main.c src/shell.c src/commands.c src/platform.c src/tokenizer.c -o myShell.exe
.\myShell.exe
```
