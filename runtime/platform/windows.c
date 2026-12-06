// Windows host layer (runtime/platform.h).
#include <windows.h>
#include "../game.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <shellapi.h>
#include <timeapi.h>
#include <io.h>
#include <psapi.h>

#include "../platform.h"
#include "x86_cpu.h"

// ---- guest address space
// The window is reserved up front and committed per region (plat_commit from the loader / kernel). Anything
// the guest touches outside a committed region is committed on its first access by the exception handler
// below, so the window behaves like macOS's all-RW reservation. The OS itself (ReadFile into a guest buffer)
// does not fault: such buffers must be inside committed regions.
static uint64_t g_lo, g_hi;
#define COMMIT_CHUNK 0x10000ull

static bool lazy_commit(uint64_t a) {
    if (a < g_lo || a >= g_hi) return false;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((void *)(uintptr_t)a, &mi, sizeof mi) || mi.State != MEM_RESERVE) return false;
    uint64_t base = a & ~(COMMIT_CHUNK - 1);
    return VirtualAlloc((void *)(uintptr_t)base, COMMIT_CHUNK, MEM_COMMIT, PAGE_READWRITE) != NULL;
}

static bool g_report_crashes;

static LONG CALLBACK vectored_handler(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || er->NumberParameters < 2) return EXCEPTION_CONTINUE_SEARCH;
    uint64_t fa = er->ExceptionInformation[1];
    if (lazy_commit(fa)) return EXCEPTION_CONTINUE_EXECUTION;
    if (g_report_crashes && rt_fault_watch(fa, ep->ContextRecord->Rip)) return EXCEPTION_CONTINUE_EXECUTION;
    return EXCEPTION_CONTINUE_SEARCH;
}

// The window keeps write tracking (MEM_WRITE_WATCH: the Vulkan renderer's vertex / index cache re-copies only pages the
// CPU wrote, runtime/nvn/vulkan/exec.c). Without it (refused): no tracking, the renderer reads guest memory in place.
static bool g_write_watch;

bool plat_reserve_guest(uint64_t lo, uint64_t hi) {
    void *p = VirtualAlloc((void *)(uintptr_t)lo, hi - lo, MEM_RESERVE | MEM_WRITE_WATCH, PAGE_READWRITE);
    if (p == (void *)(uintptr_t)lo) g_write_watch = true;
    else p = VirtualAlloc((void *)(uintptr_t)lo, hi - lo, MEM_RESERVE, PAGE_READWRITE);
    if (p != (void *)(uintptr_t)lo) return false;
    g_lo = lo;
    g_hi = hi;
    AddVectoredExceptionHandler(1, vectored_handler);
    return true;
}

int plat_written_pages(uint64_t addr, uint64_t size, uint64_t *pages, int max, uint64_t *page) {
    if (!g_write_watch || addr < g_lo || addr + size > g_hi || max <= 0) return -1;
    ULONG_PTR n = (ULONG_PTR)max;
    DWORD gran = 4096;
    if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, (void *)(uintptr_t)addr, (SIZE_T)size, (PVOID *)pages, &n, &gran) != 0) return -1;
    *page = gran;
    if (n >= (ULONG_PTR)max) ResetWriteWatch((void *)(uintptr_t)addr, (SIZE_T)size);  // (more than fit: caller takes all)
    return (int)n;
}

// Decommit everything: the range stays reserved, and pages come back zeroed when committed again (lazily).
bool plat_reset_guest(uint64_t lo, uint64_t hi) {
    return VirtualFree((void *)(uintptr_t)lo, hi - lo, MEM_DECOMMIT) != 0;
}

void plat_commit(uint64_t addr, uint64_t size) {
    if (!size) return;
    uint64_t a = addr & ~0xFFFull, e = (addr + size + 0xFFF) & ~0xFFFull;
    if (!VirtualAlloc((void *)(uintptr_t)a, e - a, MEM_COMMIT, PAGE_READWRITE))
        fprintf(stderr, "[plat] commit %llx+%llx failed (%lu)\n", (unsigned long long)addr,
                (unsigned long long)size, GetLastError());
}

int plat_protect(uint64_t addr, uint64_t size, int prot) {
    DWORD p = prot == PLAT_PROT_NONE ? PAGE_NOACCESS : prot == PLAT_PROT_READ ? PAGE_READONLY : PAGE_READWRITE, old;
    if (addr >= g_lo && addr < g_hi) plat_commit(addr, size);
    return VirtualProtect((void *)(uintptr_t)addr, size, p, &old) ? 0 : -1;
}

// ---- time
static LARGE_INTEGER qpf;

uint64_t plat_now_ns(void) {
    if (!qpf.QuadPart) QueryPerformanceFrequency(&qpf);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (uint64_t)((unsigned __int128)t.QuadPart * 1000000000u / (uint64_t)qpf.QuadPart);
}

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x2
#endif

void plat_sleep_until_ns(uint64_t t) {
    static __thread HANDLE timer;
    if (!timer) {
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer) timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
    }
    for (;;) {
        uint64_t now = plat_now_ns();
        if (now >= t) return;
        uint64_t left = t - now;
        if (left < 200000) { YieldProcessor(); continue; }  // last 0.2 ms: spin (timer slack)
        LARGE_INTEGER due = {.QuadPart = -(LONGLONG)((left - 100000) / 100)};  // relative, 100 ns units
        if (!timer || !SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) { Sleep(1); continue; }
        WaitForSingleObject(timer, INFINITE);
    }
}

void plat_thread_realtime(uint64_t period_ns) {
    (void)period_ns;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
}

// ---- process
// Without a terminal, stdout / stderr go to smm2recomp.log next to the exe, and a fatal error shows a message box
// (plat_fatal_notice) instead of vanishing. Processes started by this one (the start screen re-executing itself for
// the game) append to the same log. The exe is a console program, so started from Explorer, a shortcut or Steam it is
// given a console window of its own: that one is closed and the log written to the file as well (no Windows player
// ever had a log file before: issues #12, #30, #37). Started from a terminal, the output stays in the terminal.
static char g_log_path[MAX_PATH];
static bool g_console_freed;  // (plat_exec: the next process gets no console window either)

static void log_to_file_without_console(void) {
    HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
    if (h && h != INVALID_HANDLE_VALUE) {
        DWORD ids[2];
        if (GetConsoleProcessList(ids, 2) != 1) return;  // a terminal's console (or a pipe, no console): output there
        FreeConsole();  // the console is this process's alone: not a terminal anyone is reading
        g_console_freed = true;
    }
    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
    if (!n || n >= sizeof exe) return;
    char *slash = strrchr(exe, '\\');
    if (slash) slash[1] = 0;
    snprintf(g_log_path, sizeof g_log_path, "%s" GAME_EXE ".log", exe);
    bool append = getenv("LASRECOMP_LOG_APPEND") != NULL;
    if (!append) {  // (the last session's log is kept beside it: a crash's is gone otherwise at the next start)
        char prev[MAX_PATH + 16];
        snprintf(prev, sizeof prev, "%s" GAME_EXE ".previous.log", exe);
        plat_keep_logs(prev);
        remove(prev);
        rename(g_log_path, prev);
    }
    if (!freopen(g_log_path, append ? "ab" : "wb", stderr)) {
        // The exe's folder can't be written (a protected folder, or one an antivirus guards): the log goes to
        // %LOCALAPPDATA% instead, so there is still one to attach to a report (issue #12 had none)
        const char *la = getenv("LOCALAPPDATA");
        char dir[MAX_PATH];
        snprintf(dir, sizeof dir, "%s\\" GAME_EXE, la ? la : ".");
        CreateDirectoryA(dir, NULL);
        snprintf(g_log_path, sizeof g_log_path, "%s\\" GAME_EXE ".log", dir);
        if (!freopen(g_log_path, append ? "ab" : "wb", stderr)) { g_log_path[0] = 0; return; }
        fprintf(stderr, "[platform] the program's folder can't be written: this log is %s\n", g_log_path);
    }
    setvbuf(stderr, NULL, _IONBF, 0);
    // stdout into the log too, unless the program that started this one reads it (a launcher following --prepare's
    // progress lines: runtime/prepare.c)
    HANDLE so = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD so_type = so && so != INVALID_HANDLE_VALUE ? GetFileType(so) : FILE_TYPE_UNKNOWN;
    if (so_type != FILE_TYPE_PIPE && so_type != FILE_TYPE_DISK) _dup2(_fileno(stderr), _fileno(stdout));
    _putenv("LASRECOMP_LOG_APPEND=1");
}

// The recompiled game code is built for x86-64-v2 at least (Makefile GENARCH baseline; gamebuild.c upgrades to
// x86-64-v3 where the CPU has AVX2/FMA/BMI2): say so instead of crashing with an illegal instruction on an older CPU.
static void require_cpu(void) {
    if (x86_cpu_has_v2()) return;
    MessageBoxA(NULL, GAME_TITLE " needs a CPU with x86-64-v2 (Intel Nehalem / 2008 or newer, AMD Bulldozer or newer). "
                 "AVX2 (Haswell / Zen or newer) is used when available, but not required.",
                GAME_TITLE, MB_ICONERROR | MB_OK);
    ExitProcess(1);
}

// No Vulkan loader (vulkan-1.dll comes with the graphics driver: missing with no Vulkan driver, a basic display driver,
// most VMs and Remote Desktop): say what to install, instead of the Windows loader's "vulkan-1.dll was not found" (the
// exe doesn't import it: tools/gen_vk_shim.py).
static void require_vulkan(void) {
    extern int vk_shim_load(void);  // ($(B)/vk_shim.c)
    if (vk_shim_load()) return;
    fprintf(stderr, "FATAL: vulkan-1.dll not found: no Vulkan graphics driver\n");
    int r = MessageBoxA(NULL,
        GAME_TITLE " needs a graphics driver with Vulkan 1.3, and none was found on this PC (vulkan-1.dll is missing).\n\n"
        "Install the latest driver for your graphics card:\n"
        "    NVIDIA: nvidia.com/drivers\n"
        "    AMD: amd.com/support\n"
        "Intel graphics aren't supported.\n\n"
        "The driver from Windows Update or the PC maker is often too old. Remote Desktop and most virtual machines have "
        "no Vulkan driver: start the game on the PC itself.\n\n"
        "Open the help page?",
        GAME_TITLE, MB_ICONERROR | MB_YESNO);
    if (r == IDYES)
        ShellExecuteA(NULL, "open", "https://github.com/sumeriangod/goodjobrecomp#troubleshooting", NULL, NULL, SW_SHOWNORMAL);
    ExitProcess(1);
}

// Fatal error (rt_fatal_trace): the last FATAL / exception line of the log in a message box, when there is no console.
void plat_fatal_notice(void) {
    if (!g_log_path[0]) return;
    fflush(stderr);
    char text[1600] = GAME_TITLE " stopped because of an error.";
    FILE *f = fopen(g_log_path, "rb");
    if (f) {
        static char tail[16384];
        fseek(f, 0, SEEK_END);
        long sz = ftell(f), from = sz > (long)sizeof tail - 1 ? sz - (long)sizeof tail + 1 : 0;
        fseek(f, from, SEEK_SET);
        size_t got = fread(tail, 1, sizeof tail - 1, f);
        tail[got] = 0;
        fclose(f);
        char *line = NULL;
        for (char *p = tail; (p = strstr(p, "FATAL: ")) != NULL; p++) line = p;
        if (!line) for (char *p = tail; (p = strstr(p, "*** ")) != NULL; p++) line = p;
        if (line) {
            char *end = strchr(line, '\n');
            if (end) *end = 0;
            snprintf(text, sizeof text, GAME_TITLE " stopped because of an error:\n\n%.600s", line);
            if (strstr(line, "device lost")) {  // (the GPU stopped mid-game: not a missing driver, issue #37)
                size_t l = strlen(text);
                snprintf(text + l, sizeof text - l, "\n\nThe graphics driver stopped the game. Intel graphics aren't "
                         "supported; on NVIDIA or AMD, please report it on GitHub with the log below and what you were doing.");
            } else if (strstr(line, "Vulkan") || strstr(line, "VK_") || strstr(line, "vk")) {
                size_t l = strlen(text);
                snprintf(text + l, sizeof text - l, "\n\n" GAME_TITLE " needs an NVIDIA or AMD graphics card with a Vulkan "
                         "1.3 driver: install the latest driver for it. Intel graphics aren't supported.");
            }
        }
    }
    extern char g_fatal_hint[400];  // runtime/services/fs.c
    size_t l = strlen(text);
    if (g_fatal_hint[0]) snprintf(text + l, sizeof text - l, "\n\n%s", g_fatal_hint), l = strlen(text);
    snprintf(text + l, sizeof text - l, "\n\nDetails: %s", g_log_path);
    MessageBoxA(NULL, text, GAME_TITLE, MB_ICONERROR | MB_OK);
}

void plat_init(void) {
    log_to_file_without_console();
    require_cpu();
    require_vulkan();
    _fmode = _O_BINARY;  // fopen/open default to binary (the runtime's "r"/"w" files are binary or LF text)
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
    SetConsoleOutputCP(CP_UTF8);
    timeBeginPeriod(1);  // 1 ms Sleep / condition-variable timeouts (default 15.6 ms)
    // Opt out of EcoQoS and of Windows 11 ignoring the timer resolution while the window is occluded.
    PROCESS_POWER_THROTTLING_STATE pt = {
        .Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION,
        .ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION,
        .StateMask = 0,
    };
    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pt, sizeof pt);
}

bool plat_exe_path(char *buf, size_t size) {
    DWORD n = GetModuleFileNameA(NULL, buf, (DWORD)size);
    return n > 0 && n < size;
}

// Quote one argument the way CommandLineToArgvW / the CRT parse it back.
static void append_arg(char *out, size_t cap, const char *a) {
    size_t n = strlen(out);
    bool q = !*a || strpbrk(a, " \t\"") != NULL;
    if (n && n + 1 < cap) out[n++] = ' ';
    if (q && n + 1 < cap) out[n++] = '"';
    for (const char *p = a; *p; p++) {
        int bs = 0;
        while (*p == '\\') { bs++; p++; }
        int reps = !*p ? (q ? 2 * bs : bs) : *p == '"' ? 2 * bs + 1 : bs;
        for (int i = 0; i < reps && n + 1 < cap; i++) out[n++] = '\\';
        if (!*p) break;
        if (n + 1 < cap) out[n++] = *p;
    }
    if (q && n + 1 < cap) out[n++] = '"';
    out[n] = 0;
}

// No exec() on Windows: start the new process with the same console / standard handles, then exit.
void plat_exec(char *const argv[]) {
    STARTUPINFOW si = {.cb = sizeof si};
    PROCESS_INFORMATION pi;
    BOOL ok;
    fflush(stdout);
    fflush(stderr);
    if (!argv) {
        ok = CreateProcessW(NULL, GetCommandLineW(), NULL, NULL, TRUE, g_console_freed ? CREATE_NO_WINDOW : 0, NULL,
                            NULL, &si, &pi);
    } else {
        static char cmd[32768];
        cmd[0] = 0;
        for (int i = 0; argv[i]; i++) append_arg(cmd, sizeof cmd, argv[i]);
        static wchar_t wcmd[32768];
        MultiByteToWideChar(CP_UTF8, 0, cmd, -1, wcmd, 32768);
        ok = CreateProcessW(NULL, wcmd, NULL, NULL, TRUE, g_console_freed ? CREATE_NO_WINDOW : 0, NULL, NULL, &si, &pi);
    }
    if (!ok) return;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    ExitProcess(0);
}

// ---- diagnostics
// DLL frames are named module+offset; frames in our own executable are left to the caller, which maps
// them to guest functions (runtime/dispatch.c) - mingw builds carry DWARF, not PDB symbols.
const char *plat_symbol(uint64_t pc, uint64_t *offset) {
    static __thread char name[MAX_PATH];
    HMODULE m;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)(uintptr_t)pc, &m))
        return NULL;
    if (m == GetModuleHandleA(NULL)) return NULL;
    char path[MAX_PATH];
    if (!GetModuleFileNameA(m, path, sizeof path)) return NULL;
    const char *b = strrchr(path, '\\');
    snprintf(name, sizeof name, "%s", b ? b + 1 : path);
    if (offset) *offset = pc - (uint64_t)(uintptr_t)m;
    return name;
}

const char *rt_host_fn_name(uint64_t pc, uint64_t *offset);  // runtime/dispatch.c

void plat_print_backtrace(void) {
    void *bt[64];
    USHORT n = RtlCaptureStackBackTrace(0, 64, bt, NULL);
    uint64_t exe = (uint64_t)(uintptr_t)GetModuleHandleA(NULL);
    for (int i = 0; i < n; i++) {
        uint64_t pc = (uint64_t)(uintptr_t)bt[i], off = 0;
        const char *s = plat_symbol(pc, &off);
        if (!s) s = rt_host_fn_name(pc, &off);
        if (s) fprintf(stderr, "  #%-2d %016llx %s+%llx\n", i, (unsigned long long)pc, s, (unsigned long long)off);
        else fprintf(stderr, "  #%-2d %016llx " GAME_EXE "+%llx\n", i, (unsigned long long)pc,
                     (unsigned long long)(pc - exe));
    }
}

static LONG WINAPI unhandled_filter(EXCEPTION_POINTERS *ep) {
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    uint64_t fa = er->NumberParameters >= 2 ? er->ExceptionInformation[1] : 0;
    char what[48];
    snprintf(what, sizeof what, "exception %08lx", er->ExceptionCode);
    // x64 has no link register: report the return address on top of the stack (valid at function entry).
    uint64_t lr = 0;
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery((void *)(uintptr_t)ep->ContextRecord->Rsp, &mi, sizeof mi) && mi.State == MEM_COMMIT)
        lr = *(uint64_t *)(uintptr_t)ep->ContextRecord->Rsp;
    rt_fault_report(what, fa, ep->ContextRecord->Rip, lr);
}

void plat_crash_handler_install(void) {
    ULONG guarantee = 64 << 10;  // room for the report after a stack overflow
    SetThreadStackGuarantee(&guarantee);
    if (g_report_crashes) return;
    g_report_crashes = true;
    SetUnhandledExceptionFilter(unhandled_filter);
}

// ---- POSIX shims (win_compat.h)
static ssize_t prw(int fd, void *buf, size_t n, off_t off, bool write) {
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    if (h == INVALID_HANDLE_VALUE) return -1;
    size_t done = 0;
    while (done < n) {
        OVERLAPPED ov = {0};
        uint64_t o = (uint64_t)off + done;
        ov.Offset = (DWORD)o;
        ov.OffsetHigh = (DWORD)(o >> 32);
        DWORD chunk = n - done > 0x40000000 ? 0x40000000 : (DWORD)(n - done), got = 0;
        BOOL ok = write ? WriteFile(h, (const char *)buf + done, chunk, &got, &ov)
                        : ReadFile(h, (char *)buf + done, chunk, &got, &ov);
        if (!ok) {
            if (GetLastError() == ERROR_HANDLE_EOF) break;
            return done ? (ssize_t)done : -1;
        }
        if (!got) break;
        done += got;
    }
    return (ssize_t)done;
}
ssize_t pread(int fd, void *buf, size_t n, off_t off) { return prw(fd, buf, n, off, false); }
ssize_t pwrite(int fd, const void *buf, size_t n, off_t off) { return prw(fd, (void *)buf, n, off, true); }

// ---- child processes
static HANDLE g_job;  // (plat_spawn: every child, and what each one starts)

// Windows moves a minimized window's child processes to the efficiency cores (measured: a minimized launcher's compilers
// left the P-cores half idle, the game code build took twice as long). Opted out one by one, as it isn't inherited: zig cc
// compiles in a child of its own.
void plat_children_full_speed(void) {
    struct { JOBOBJECT_BASIC_PROCESS_ID_LIST l; ULONG_PTR more[255]; } ids;
    if (!g_job || !QueryInformationJobObject(g_job, JobObjectBasicProcessIdList, &ids, sizeof ids, NULL)) return;
    PROCESS_POWER_THROTTLING_STATE pt = {.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION,
                                         .ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED, .StateMask = 0};
    for (DWORD i = 0; i < ids.l.NumberOfProcessIdsInList; i++) {
        HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, (DWORD)ids.l.ProcessIdList[i]);
        if (h) SetProcessInformation(h, ProcessPowerThrottling, &pt, sizeof pt), CloseHandle(h);
    }
}

PlatProc plat_spawn(const char *const argv[], const char *log_path, bool append_log) {
    static __thread char cmd[32768];
    cmd[0] = 0;
    for (int i = 0; argv[i]; i++) append_arg(cmd, sizeof cmd, argv[i]);
    static __thread wchar_t wcmd[32768], wlog[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, cmd, -1, wcmd, 32768);
    MultiByteToWideChar(CP_UTF8, 0, log_path ? log_path : "NUL", -1, wlog, MAX_PATH);
    SECURITY_ATTRIBUTES sa = {.nLength = sizeof sa, .bInheritHandle = TRUE};
    HANDLE log = CreateFileW(wlog, append_log ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             &sa, append_log ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (log == INVALID_HANDLE_VALUE) return 0;
    STARTUPINFOW si = {.cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES, .hStdInput = NULL, .hStdOutput = log,
                       .hStdError = log};
    PROCESS_INFORMATION pi;
    // CreateProcess doesn't resolve relative paths written with '/' (e.g. a helper under tools/): pass the program
    // as a full path, like posix_spawn takes it as given
    static __thread wchar_t wprog[MAX_PATH], wfull[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, argv[0], -1, wprog, MAX_PATH);
    for (wchar_t *p = wprog; *p; p++) if (*p == L'/') *p = L'\\';
    const wchar_t *app = GetFullPathNameW(wprog, MAX_PATH, wfull, NULL) ? wfull : NULL;
    BOOL ok = CreateProcessW(app, wcmd, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, NULL, &si, &pi);
    if (!ok) fprintf(stderr, "[plat] could not start %s (error %lu)\n", argv[0], GetLastError());
    CloseHandle(log);
    if (!ok) return 0;
    // every child in one job that ends with this process (a compiler's own children too: no leftovers on quit)
    HANDLE job = g_job;
    if (!job && (job = g_job = CreateJobObjectW(NULL, NULL))) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {0};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
    if (job) AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    return (PlatProc)pi.hProcess;
}

void plat_proc_kill(PlatProc p) {  // (what it started ends with this process: the job above)
    TerminateProcess((HANDLE)p, 255);
    WaitForSingleObject((HANDLE)p, INFINITE);
    CloseHandle((HANDLE)p);
}

int plat_proc_wait(PlatProc p, bool block) {
    HANDLE h = (HANDLE)p;
    DWORD w = WaitForSingleObject(h, block ? INFINITE : 0);
    if (w == WAIT_TIMEOUT) return -1;
    if (w != WAIT_OBJECT_0) return 255;  // (not a process we can wait for: ended as far as the caller is concerned)
    DWORD code = 255;
    GetExitCodeProcess(h, &code);
    CloseHandle(h);
    return code > 255 ? 255 : (int)code;  // (a crash's NTSTATUS, e.g. 0xC0000409, is not "still running" (-1))
}

bool plat_remove_tree(const char *dir) {
    // SHFileOperation wants a double-NUL-terminated path with backslashes
    static __thread wchar_t w[MAX_PATH + 2];
    int n = MultiByteToWideChar(CP_UTF8, 0, dir, -1, w, MAX_PATH);
    if (n <= 1) return false;
    w[n] = 0;
    for (wchar_t *p = w; *p; p++) if (*p == L'/') *p = L'\\';
    SHFILEOPSTRUCTW op = {.wFunc = FO_DELETE, .pFrom = w, .fFlags = FOF_NO_UI};
    return SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted;
}

// End the process at once, skipping DLL teardown (from an atexit handler, after flushing). Exit status 0.
void plat_terminate(void) { TerminateProcess(GetCurrentProcess(), 0); }

uint64_t plat_memory_used(uint64_t *left) {
    *left = 0;
    PROCESS_MEMORY_COUNTERS pmc;
    return K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc) ? (uint64_t)pmc.WorkingSetSize : 0;
}

// LARECOMP_SAMPLE=<after s>:<for s> (dev): the calling thread, sampled every ~1 ms from another thread, one line per
// sample in build/samples.txt: "time_ns module+offset exe+offset..." - where it is, then its callers in this exe (up to
// 6): who waits, when it's in a system DLL or winpthreads. Symbols: the exe's PDB (link/).
typedef struct { HANDLE th; double after, len; } SampleArg;
static const char *sample_module(uint64_t a, uint64_t *base) {
    static char name[MAX_PATH];
    HMODULE m = NULL;
    strcpy(name, "?");
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(uintptr_t)a, &m)) {
        GetModuleFileNameA(m, name, sizeof name);
        char *s = strrchr(name, '\\');
        if (s) memmove(name, s + 1, strlen(s));
    }
    *base = (uint64_t)(uintptr_t)m;
    return name;
}
static DWORD WINAPI sample_thread(LPVOID p) {
    SampleArg a = *(SampleArg *)p;
    free(p);
    enum { N = 1 << 17 };
    enum { D = 6 };  // exe frames kept per sample (the first are often winpthreads' own, statically linked)
    static uint64_t ts[N], rip[N], own[N][D];
    MODULEINFO mi = {0};
    GetModuleInformation(GetCurrentProcess(), GetModuleHandleA(NULL), &mi, sizeof mi);
    uint64_t lo = (uint64_t)(uintptr_t)mi.lpBaseOfDll, hi = lo + mi.SizeOfImage, n = 0;
    Sleep((DWORD)(a.after * 1000));
    uint64_t end = plat_now_ns() + (uint64_t)(a.len * 1e9);
    while (plat_now_ns() < end && n < N) {
        if (SuspendThread(a.th) != (DWORD)-1) {
            CONTEXT c = {.ContextFlags = CONTEXT_FULL};
            if (GetThreadContext(a.th, &c)) {  // (unwound while still suspended: its stack can't change under us)
                ts[n] = plat_now_ns(), rip[n] = c.Rip;
                memset(own[n], 0, sizeof own[n]);
                for (int d = 0, k = 0; d < 48 && k < D && c.Rip; d++) {
                    DWORD64 ib;
                    PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &ib, NULL);
                    if (!f) { c.Rip = *(DWORD64 *)(uintptr_t)c.Rsp; c.Rsp += 8; }  // (a leaf)
                    else {
                        PVOID hd;
                        DWORD64 ef;
                        RtlVirtualUnwind(UNW_FLAG_NHANDLER, ib, c.Rip, f, &c, &hd, &ef, NULL);
                    }
                    if (c.Rip >= lo && c.Rip < hi) own[n][k++] = c.Rip;  // (callers: return addresses in the exe)
                }
                n++;
            }
            ResumeThread(a.th);
        }
        Sleep(1);
    }
    FILE *f = fopen("build/samples.txt", "w");
    if (!f) return 0;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t b;
        const char *m = sample_module(rip[i], &b);
        fprintf(f, "%llu %s+%llx", (unsigned long long)ts[i], m, (unsigned long long)(rip[i] - b));
        for (int k = 0; k < D && own[i][k]; k++) fprintf(f, " mpsrecomp.exe+%llx", (unsigned long long)(own[i][k] - lo));
        fputc('\n', f);
    }
    fclose(f);
    fprintf(stderr, "[sample] %llu samples -> build/samples.txt\n", (unsigned long long)n);
    return 0;
}
// LARECOMP_SAMPLE_ALL=<after s>:<for s> (dev): every guest thread, sampled every ~5 ms: where each one is - running the
// game's code (by guest function), in the runtime or a system DLL, in a syscall (waiting, mostly) or waiting for its
// console core (kernel.c "cores") - into build/samples_all.txt ("ms thread state place": state run / host / svc / core),
// written out every 5 s (a game closed early keeps what was sampled). Sums by thread and function: a script over the file.
// shortcut: a thread that ends and is freed between the snapshot and its sample is read after free; dev only.
#include <pthread.h>

#include "../kernel.h"
const char *rt_host_fn_name(uint64_t pc, uint64_t *offset);  // runtime/dispatch.c
typedef struct { uint32_t ms, tid; uint8_t state; uint64_t rip; } AllSample;  // state: 0 run, 2 svc, 3 core (1: host)
static const char *const sample_state_names[] = {"run", "host", "svc", "core"};
static void sample_all_write(FILE *f, AllSample *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        uint64_t off = 0, b;
        const char *where = s[i].state == 0 ? rt_host_fn_name(s[i].rip, &off) : NULL;
        if (s[i].state == 0 && !where) s[i].state = 1;  // (not the game's code: the runtime, a system DLL)
        if (!where) where = sample_module(s[i].rip, &b), off = s[i].rip - b;
        fprintf(f, "%u %u %s %s+%llx\n", s[i].ms, s[i].tid, sample_state_names[s[i].state], where, (unsigned long long)off);
    }
    fflush(f);
}
static DWORD WINAPI sample_all_thread(LPVOID p) {
    double after = ((double *)p)[0], len = ((double *)p)[1];
    free(p);
    Sleep((DWORD)(after * 1000));
    enum { N = 1 << 17, T = 128 };  // (written out every 5 s, so a game closed early keeps what was sampled)
    AllSample *s = malloc(N * sizeof *s);
    FILE *f = fopen("build/samples_all.txt", "w");
    if (!s || !f) return 0;
    size_t n = 0, total = 0;
    KThread *th[T];
    uint64_t t0 = plat_now_ns(), end = t0 + (uint64_t)(len * 1e9), flush_at = t0 + 5000000000ull;
    LOG("[sample-all] sampling every guest thread for %.0f s -> build/samples_all.txt\n", len);
    while (plat_now_ns() < end) {
        int k = kernel_threads_snapshot(th, T);
        for (int i = 0; i < k && n < N; i++) {
            KThread *t = th[i];
            HANDLE h = (HANDLE)pthread_gethandle(t->host);
            if (!h) continue;
            uint8_t st = (t->last_svc & 0x100) ? 2 : t->want_core ? 3 : 0;
            if (SuspendThread(h) == (DWORD)-1) continue;
            CONTEXT c = {.ContextFlags = CONTEXT_CONTROL};
            if (GetThreadContext(h, &c))
                s[n].ms = (uint32_t)((plat_now_ns() - t0) / 1000000), s[n].tid = (uint32_t)t->id, s[n].state = st, s[n].rip = c.Rip, n++;
            ResumeThread(h);
        }
        if (plat_now_ns() >= flush_at || n + T >= N) {
            sample_all_write(f, s, n);
            total += n, n = 0;
            flush_at = plat_now_ns() + 5000000000ull;
        }
        Sleep(5);  // (~70 threads: every 1 ms slowed the game)
    }
    sample_all_write(f, s, n);
    fclose(f);
    LOG("[sample-all] %llu samples -> build/samples_all.txt\n", (unsigned long long)(total + n));
    free(s);
    return 0;
}

void plat_sample_this_thread(void) {
    static bool started_all;
    const char *ea = getenv("LARECOMP_SAMPLE_ALL");
    if (ea && !started_all) {
        started_all = true;
        double *a = calloc(2, sizeof *a);
        a[1] = 60;
        sscanf(ea, "%lf:%lf", &a[0], &a[1]);
        CloseHandle(CreateThread(NULL, 0, sample_all_thread, a, 0, NULL));
    }
    const char *e = getenv("LARECOMP_SAMPLE");
    static bool started;
    if (!e || started) return;
    started = true;
    SampleArg *a = calloc(1, sizeof *a);
    a->len = 5;
    sscanf(e, "%lf:%lf", &a->after, &a->len);
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &a->th, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CloseHandle(CreateThread(NULL, 0, sample_thread, a, 0, NULL));
}
