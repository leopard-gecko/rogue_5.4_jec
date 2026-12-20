/* Windows code pages and console modes, separate from curses rendering.
 * A Windows Terminal handoff can leave the initial console unavailable.
 * Capture each original value on its first successful query, before
 * modifying it, and never replace it on later refresh/shell/replay calls.
 */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#undef MOUSE_MOVED
#include <curses.h>
#include "jec_win_console.h"

static UINT old_cp, old_outcp;
static DWORD old_outmode, old_inmode;
static int have_outmode, have_inmode, capture_closed;

void
jec_win_restore_modes(void)
{
    fflush(stdout); fflush(stderr);
    if (have_inmode) SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), old_inmode);
    if (have_outmode) SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), old_outmode);
    if (old_cp) SetConsoleCP(old_cp);
    if (old_outcp) SetConsoleOutputCP(old_outcp);
}

void
jec_win_game_modes(void)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    /* Retry failed initial queries, e.g. once a late ConPTY is attached.
       A zero code page or unavailable mode cannot be restored: do not
       modify it until we have a valid original value. */
    if (!capture_closed) {
        if (!old_cp) old_cp = GetConsoleCP();
        if (!old_outcp) old_outcp = GetConsoleOutputCP();
        if (!have_inmode)
            have_inmode = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &old_inmode);
    }
    if (GetConsoleMode(out, &mode)) {
        if (!capture_closed && !have_outmode) { old_outmode = mode; have_outmode = 1; }
        if (have_outmode)
            SetConsoleMode(out, mode | ENABLE_PROCESSED_OUTPUT |
                                          ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
    if (old_cp) SetConsoleCP(CP_UTF8);
    if (old_outcp) SetConsoleOutputCP(CP_UTF8);
}

/* Last snapshot before PDCurses can change the console. If it was still
 * missing here, let PDCurses own that part of the state: capturing its raw
 * game mode as an "original" would undo endwin's restoration. */
void
jec_win_before_curses(void)
{
    jec_win_game_modes();
    capture_closed = 1;
}

void
jec_win_init(void)
{
    static int registered;
    const char *vt = getenv("PDC_VT");
    if (!registered && atexit(jec_win_restore_modes) == 0) registered = 1;
    jec_win_game_modes();
    if (!vt || !strstr(vt, "RGB")) {
        char *s = malloc((vt ? strlen(vt) : 0) + 5);
        if (s) {
            sprintf(s, "%s RGB", vt ? vt : "");
            _putenv_s("PDC_VT", s);
            free(s);
        }
    }
}
#endif
