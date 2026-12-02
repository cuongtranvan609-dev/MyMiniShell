# MyMiniShell (`myShell`)

Một shell dòng lệnh đơn giản viết bằng ngôn ngữ **C (C11)** sử dụng **Win32 API** cho bài thực hành **Project 1: Tiny shell** (Quản lý tiến trình trên Windows).

---

## Tính năng chính

- **Thực thi tiến trình ở 2 chế độ (qua `CreateProcessA`)**:
  - **Foreground mode**: Shell chờ tiến trình con kết thúc (`WaitForSingleObject`) rồi mới hiển thị lại dấu nhắc `myShell\>`.
  - **Background mode** (`<lệnh> &` hoặc `<lệnh>&`): Tiến trình chạy song song với shell, được tạo bằng cờ `CREATE_NEW_PROCESS_GROUP` và chuyển hướng I/O sang `NUL` để không chiếm dụng bàn phím/màn hình của shell.
- **Quản lý tiến trình con bằng Win32 API**:
  - `list` — In danh sách các tiến trình con đang theo dõi gồm `PID`, `Cmd name` và `Status` (`Running` / `Stopped`), tự động loại bỏ các tiến trình đã thoát.
  - `stop <pid>` — Tạm dừng (suspend) một tiến trình nền bằng `CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)`, `OpenThread` và `SuspendThread`.
  - `resume <pid>` — Cho tiến trình nền đã tạm dừng chạy tiếp bằng `ResumeThread`.
  - `kill <pid>` — Kết thúc tiến trình nền bằng `OpenProcess(PROCESS_TERMINATE, ...)` và `TerminateProcess`.
- **Xử lý tín hiệu ngắt `Ctrl + C`**:
  - Bắt sự kiện qua `SetConsoleCtrlHandler` để kết thúc tiến trình foreground đang chạy (`TerminateProcess`) mà không làm thoát `myShell`.
- **Thực thi file Batch (`*.bat` / `*.cmd`)**:
  - Tự động phát hiện file `.bat` / `.cmd` (kể cả khi gõ tên không kèm đuôi, ví dụ `test` hoặc `test.bat`) và chạy thông qua `cmd.exe /C`.
- **Các lệnh tích hợp sẵn (không phân biệt chữ hoa/thường)**:
  - `help` — Hiển thị hướng dẫn và danh sách lệnh.
  - `exit` — Gửi tín hiệu kết thúc tới toàn bộ tiến trình nền còn đang chạy rồi thoát `myShell`.
  - `cd [thư_mục]` — Đổi thư mục làm việc (`~` để về `%USERPROFILE%`), hoặc in thư mục hiện tại nếu không truyền tham số.
  - `dir [đường_dẫn]` — Liệt kê tập tin và thư mục bằng `FindFirstFileA` / `FindNextFileA`.
  - `cls` / `clear` — Xóa màn hình console.
  - `date` / `time` — Hiển thị ngày và giờ hệ thống hiện tại (`GetLocalTime`).
  - `path [giá_trị_mới]` — Xem từng đường dẫn trong biến môi trường `PATH` hoặc đặt lại `PATH`.
  - `addpath <thư_mục>` — Thêm một thư mục vào cuối biến môi trường `PATH` (qua `GetEnvironmentVariableA` / `SetEnvironmentVariableA`).
- **Thông báo lỗi lệnh không hợp lệ**: In `Bad command or file name...` khi không tìm thấy chương trình.

---

## Cấu trúc mã nguồn

```text
MyMiniShell/
├── Makefile          # Cấu hình biên dịch bằng GCC / mingw32-make
├── myShell.exe       # File thực thi biên dịch sẵn cho Windows 64-bit
├── test.bat          # Script batch mẫu để kiểm thử
└── src/
    ├── main.c        # Điểm khởi chạy chương trình
    ├── shell.h/.c    # Vòng lặp chính của shell, đọc input và xử lý Ctrl+C
    ├── tokenizer.h/.c# Tách lệnh, hỗ trợ dấu ngoặc kép "..." và hậu tố &
    ├── commands.h/.c # Cài đặt các lệnh built-in (help, list, stop, resume, kill, ...)
    └── platform.h/.c # Tương tác trực tiếp với Win32 API (tiến trình, luồng, thư mục, thời gian, PATH)
```

---

## Cách chạy và biên dịch

### 1. Chạy ngay bằng file có sẵn
Mở **PowerShell** hoặc **Command Prompt (CMD)** tại thư mục dự án và chạy:

```powershell
.\myShell.exe
```

### 2. Tự biên dịch lại từ mã nguồn (MinGW-w64 / GCC)
Yêu cầu đã cài `gcc` (ví dụ qua MSYS2 UCRT64 / MinGW-w64):

```powershell
mingw32-make
.\myShell.exe
```

Hoặc biên dịch trực tiếp bằng `gcc`:

```powershell
gcc -std=c11 -Wall -Wextra -Werror -O2 src/main.c src/shell.c src/commands.c src/platform.c src/tokenizer.c -o myShell.exe
.\myShell.exe
```

---

## Hướng dẫn kiểm thử nhanh trong `myShell\>`

```text
myShell\>help
myShell\>dir
myShell\>date
myShell\>time
myShell\>path
myShell\>addpath C:\test
myShell\>test.bat
myShell\>notepad &
myShell\>list
myShell\>stop <PID>
myShell\>list
myShell\>resume <PID>
myShell\>list
myShell\>kill <PID>
myShell\>ping -n 20 127.0.0.1     (nhấn Ctrl + C để hủy foreground process)
myShell\>exit
```
