/* Windows terminal lifecycle; based on the console approach in 5.4.5 JEC.
 * PDCurses owns the screen; the supplementary Unicode repair preserves
 * the renderer's colors and cursor. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#undef MOUSE_MOVED
#include <curses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <wchar.h>
#include "jec_win_console.h"
#include "jec_win_text.h"

static int live, resume_pending, desired = 1, applied = -1;
static int cursor_refresh_pending;
static int resize_permission;
static WINDOW *input_window;

static HANDLE
vt_output(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    if (!out || out == INVALID_HANDLE_VALUE) return NULL;
    if (GetConsoleMode(out, &mode)) {
        if ((mode & (ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            == (ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            return out;
        return NULL;
    }
    /* Recognize actual MSYS2/Cygwin pseudo-terminal pipes, not arbitrary
       redirected pipes in a shell that happens to have TERM/MSYSTEM set. */
    if (GetFileType(out) == FILE_TYPE_PIPE) {
        union {
            FILE_NAME_INFO info;
            wchar_t storage[1024];
        } name;
        const char *term = getenv("TERM");
        if (term && *term && strcmp(term, "dumb") &&
            GetFileInformationByHandleEx(out, FileNameInfo, &name, sizeof name)) {
            DWORD n = name.info.FileNameLength / sizeof(wchar_t);
            if (n < (sizeof name - offsetof(FILE_NAME_INFO, FileName)) / sizeof(wchar_t)) {
                name.info.FileName[n] = L'\0';
                if ((wcsstr(name.info.FileName, L"msys-") ||
                     wcsstr(name.info.FileName, L"cygwin-")) &&
                    wcsstr(name.info.FileName, L"-pty"))
                    return out;
            }
        }
    }
    return NULL;
}

int jec_win_vt_ready(void) { return vt_output() != NULL; }

static void
send_vt(const char *seq)
{
    DWORD n;
    HANDLE out = vt_output();
    if (!out) return;
    fflush(stdout);
    (void)WriteFile(out, seq, (DWORD)strlen(seq), &n, NULL);
}

void
jec_win_cursor_visible(int show)
{
    desired = !!show;
    if (!live || !stdscr || isendwin() || resume_pending || desired == applied)
        return;
    (void)curs_set(desired);
    applied = desired;
    if (desired) {
        /* Curses can skip physical positioning during a hidden frame.
         * Let its next refresh position the displayed window, rather
         * than using a stale curscr coordinate in a terminal command. */
        cursor_refresh_pending = 1;
        send_vt("\033[0 q");
    }
}

int
jec_win_refresh(WINDOW *win, int remember)
{
    int rc, rows, cols, y, full;
    unsigned char dirty[256];
    if (!win) return ERR;
    /* A failed save can return after endwin without the shell path. */
    if (!live) jec_win_console_begin();
    if (resume_pending || isendwin()) {
        jec_win_game_modes();
        resume_pending = 1;
    }
    /* Only repair rows which can have been overwritten by this redraw.
     * On a full repaint or resume, all rows need consideration. */
    getmaxyx(win, rows, cols);
    (void)cols;
    full = resume_pending || is_cleared(win) || (curscr && is_cleared(curscr));
    if (rows > 0 && rows <= (int)sizeof dirty)
        for (y = 0; y < rows; ++y)
            dirty[y] = (unsigned char)(full || is_linetouched(win, y));
    /* The renderer may move the visible cursor over the whole screen. */
    if (desired || resume_pending) send_vt("\033[?25l");
    rc = wrefresh(win);
    if (rc != ERR) {
        /* Consume deferred palette repaint before restoring the profile
           shape. PDCursesMod can select an underline during that repaint. */
        (void)napms(0);
        if (jec_win_vt_ready())
            jec_win_restore_nonbmp(win, send_vt,
                rows > 0 && rows <= (int)sizeof dirty ? dirty : NULL, rows);
        if (resume_pending || applied != desired) {
            (void)curs_set(desired);
            applied = desired;
            cursor_refresh_pending = desired;
        } else if (!is_leaveok(win) && remember) {
            cursor_refresh_pending = 0;
        }
        /* 5.3 JEC: ordinary refreshes must not send absolute cursor
         * coordinates outside curses. The Unicode repair restores the
         * actual terminal cursor, not an inferred window position. */
        resume_pending = 0;
        if (remember) input_window = win;
    }
    /* A failed refresh must still leave the requested visibility intact. */
    send_vt(desired ? "\033[?25h\033[0 q" : "\033[?25l");
    return rc;
}

WINDOW *
jec_win_input_window(void)
{
    WINDOW *win = input_window ? input_window : stdscr;
    int y, x, by, bx, py, px, redraw;
    if (win) {
        keypad(win, TRUE);
        /* Native event input never implicitly refreshes. For a prompt
         * which has moved since the previous frame, and for the curses
         * PTY fallback, explicitly update the intended window first.
         * Logical positions are only compared to decide on refresh. */
        if (live && !resume_pending && !isendwin()) {
            redraw = is_wintouched(win) || cursor_refresh_pending;
            if (!redraw && !is_leaveok(win) && curscr) {
                getyx(win, y, x);
                getbegyx(win, by, bx);
                getyx(curscr, py, px);
                redraw = y + by != py || x + bx != px;
            }
            if (redraw)
                (void)jec_win_refresh(win, TRUE);
        }
    }
    return win;
}

void
jec_win_forget_window(WINDOW *win)
{
    if (input_window == win) input_window = NULL;
}

void
jec_win_console_end(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode, wanted;
    /* endwin may disable VT and force a block cursor. Reset after it. */
    if (!live) return;
    if (GetConsoleMode(out, &mode)) {
        wanted = mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (wanted == mode || SetConsoleMode(out, wanted)) {
            send_vt("\033[0m\033[0 q\033[?25h");
            if (wanted != mode) (void)SetConsoleMode(out, mode);
        }
    } else send_vt("\033[0m\033[0 q\033[?25h");
    live = 0;
    input_window = NULL;
    applied = -1;
    cursor_refresh_pending = 0;
    resume_pending = 1;
}

static void
console_exit(void)
{
    if (live && stdscr && !isendwin()) (void)endwin();
    jec_win_console_end();
}

void
jec_win_console_begin(void)
{
    static int registered;
    if (!registered && atexit(console_exit) == 0) registered = 1;
    live = 1;
    input_window = NULL;
    applied = -1;
    cursor_refresh_pending = 0;
    resume_pending = 1;
    jec_win_game_modes();
}

/* 80x24 request for a fresh direct launch, never a shared shell. */
static int
launcher_kind(const wchar_t *name)
{
    static const wchar_t *shells[] = {
        L"cmd.exe", L"powershell.exe", L"pwsh.exe", L"bash.exe", L"sh.exe",
        L"mintty.exe", L"wsl.exe", L"zsh.exe", L"fish.exe", L"nu.exe"
    };
    static const wchar_t *launchers[] = {
        L"explorer.exe", L"WindowsTerminal.exe", L"WindowsTerminalPreview.exe",
        L"OpenConsole.exe", L"conhost.exe", L"wt.exe"
    };
    unsigned i;
    for (i = 0; i < sizeof shells / sizeof shells[0]; ++i)
        if (!lstrcmpiW(name, shells[i])) return -1;
    for (i = 0; i < sizeof launchers / sizeof launchers[0]; ++i)
        if (!lstrcmpiW(name, launchers[i])) return 1;
    return 0;
}

/* -1: existing shell or redirection; 0: inspection incomplete (retry);
 *  1: confirmed direct launch. Windows Terminal can briefly have multiple
 * console clients during its handoff. As in 5.4.5, a recognized launcher
 * may be approved even then, provided no attached client is a shell.
 * Unknown parents must have a private console. Never infer that no shell
 * exists from a failed/truncated snapshot or an unresolved client PID. */
static int
direct_state(int *sole_client)
{
    DWORD pids[64], count, self = GetCurrentProcessId(), parent = 0, mode;
    HANDLE snap, in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    PROCESSENTRY32W e;
    unsigned i, seen = 0;
    int parent_type = 0, have_self = 0, shell = 0;
    unsigned char found[64] = {0};
    *sole_client = 0;
    /* Console handles may be temporarily missing during the handoff.
       A real file/pipe redirection is not an interactive direct launch. */
    if (!GetConsoleMode(in, &mode) || !GetConsoleMode(out, &mode)) {
        DWORD input_type = GetFileType(in), output_type = GetFileType(out);
        if (input_type == FILE_TYPE_DISK || input_type == FILE_TYPE_PIPE ||
            output_type == FILE_TYPE_DISK || output_type == FILE_TYPE_PIPE)
            return -1;
        return 0;
    }
    count = GetConsoleProcessList(pids, sizeof pids / sizeof pids[0]);
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    e.dwSize = sizeof e;
    if (Process32FirstW(snap, &e)) do {
        if (e.th32ProcessID == self) {
            parent = e.th32ParentProcessID;
            have_self = 1;
            break;
        }
    } while (Process32NextW(snap, &e));
    if (have_self && Process32FirstW(snap, &e)) do {
        int kind = launcher_kind(e.szExeFile);
        if (e.th32ProcessID == parent) parent_type = kind;
        if (count <= sizeof pids / sizeof pids[0]) {
            for (i = 0; i < count; ++i)
                if (pids[i] == e.th32ProcessID && !found[i]) {
                    found[i] = 1;
                    ++seen;
                    if (kind < 0 && e.th32ProcessID != self) shell = 1;
                }
        }
    } while (Process32NextW(snap, &e));
    CloseHandle(snap);
    if (parent_type < 0 || shell) return -1;
    if (!have_self || !count || count > sizeof pids / sizeof pids[0] ||
        seen != count) return 0;
    for (i = 0; i < count; ++i)
        if (pids[i] == self) break;
    if (i == count) return 0;
    *sole_client = count == 1;
    return parent_type == 1 || *sole_client ? 1 : -1;
}

int
jec_win_is_direct_launch(void)
{
    int sole;
    return direct_state(&sole) == 1;
}

/* Only the no-argument start menu with an existing save needs to wait for
 * the handoff before curses starts. Do not delay an identified shell. */
int
jec_win_wait_direct_launch(void)
{
    int i, state, sole;
    for (i = 0; i < 8; ++i) {
        state = direct_state(&sole);
        if (state != 0) return state == 1;
        if (i != 7) Sleep(50);
    }
    return 0;
}

static void
resize_classic(HANDLE out)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    COORD size = {80,24}, largest, expanded;
    SMALL_RECT rect;
    if (!GetConsoleScreenBufferInfo(out, &info)) return;
    largest = GetLargestConsoleWindowSize(out);
    if (largest.X < size.X || largest.Y < size.Y) return;
    rect.Left = rect.Top = 0;
    rect.Right = min(info.srWindow.Right - info.srWindow.Left + 1, size.X) - 1;
    rect.Bottom = min(info.srWindow.Bottom - info.srWindow.Top + 1, size.Y) - 1;
    if (!SetConsoleWindowInfo(out, TRUE, &rect)) return;
    expanded.X = max(info.dwSize.X, size.X);
    expanded.Y = max(info.dwSize.Y, size.Y);
    if (!SetConsoleScreenBufferSize(out, expanded)) return;
    if (!SetConsoleScreenBufferSize(out, size)) return;
    rect.Right = size.X - 1; rect.Bottom = size.Y - 1;
    (void)SetConsoleWindowInfo(out, TRUE, &rect);
}

static int
try_resize(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    int state, sole;
    HWND hwnd;
    if (resize_permission < 0) return -1;
    state = direct_state(&sole);
    if (state < 0) { resize_permission = -1; return -1; }
    if (state != 1) return 0;
    resize_permission = 1;
    hwnd = GetConsoleWindow();
    if (sole && hwnd && IsWindowVisible(hwnd)) resize_classic(out);
    /* PDCurses initialization or a late handoff may have disabled VT.
       Enable it before sending the resize request, never print it literally. */
    jec_win_game_modes();
    send_vt("\033[8;24;80t");
    return 1;
}

void
jec_win_resize_direct_launch(void)
{
    resize_permission = 0;
    try_resize();
}

void
jec_win_retry_direct_launch_resize(void)
{
    HANDLE out;
    CONSOLE_SCREEN_BUFFER_INFO info;
    int i, rows = 0, cols = 0, state;
    /* The first call may have been inconclusive. Repeat inspection even
       after initscr, but never resize an identified existing shell. */
    for (i = 0; i < 8; ++i) {
        state = try_resize();
        if (state != 0) break;
        if (i != 7) Sleep(50);
    }
    if (state != 1) return;
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    /* A ConPTY request is asynchronous. Allow at most 350ms, before any
       game window exists, including when a saved game is reconstructed. */
    for (i = 0; i < 8; ++i) {
        if (!GetConsoleScreenBufferInfo(out, &info)) return;
        rows = info.srWindow.Bottom - info.srWindow.Top + 1;
        cols = info.srWindow.Right - info.srWindow.Left + 1;
        if (rows == 24 && cols == 80) break;
        if (i != 7) Sleep(50);
    }
    if (rows > 0 && cols > 0 && (LINES != rows || COLS != cols))
        (void)resize_term(0, 0);
}
#endif
