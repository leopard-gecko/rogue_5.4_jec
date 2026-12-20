/* Windows replay (r/R from the final score screen). */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#undef MOUSE_MOVED
#include <curses.h>
#include "jec_win_console.h"
#include "jec_win_launch.h"

/* -1: initially launched game; 0/1: replay child of a shell/direct launch.
 * The child must bypass the saved-game menu and preserve diagnostic policy.
 */
static int replay_child_direct = -1;
void jec_win_replay_set_child(int direct) { replay_child_direct = !!direct; }
int jec_win_replay_child_direct(void) { return replay_child_direct; }

/* The parent must not react to console Ctrl+C/Break while its child owns
 * the game and may have opened a shell. A real handler is process-local,
 * unlike SetConsoleCtrlHandler(NULL, TRUE), which children inherit.
 */
static BOOL WINAPI
replay_wait_ctrl(DWORD event)
{
    return event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT;
}

/* Windows _wexecv uses _P_OVERLAY, which terminates the process the
 * launching shell is waiting on. A synchronous child keeps that process
 * alive until the actual game ends. Further replays return a private
 * exit status to this same supervisor instead of accumulating processes.
 *
 * The filename given to the CRT must be unquoted; its argv[0] must be
 * explicitly quoted because the CRT joins argument strings. The path
 * comes from Windows, not the shell or the player.
 */
int
jec_win_replay(void)
{
    wchar_t path[32768], *arg0;
    const wchar_t *args[3], *child_arg;
    DWORD n;
    intptr_t status;
    int saved;
    if (replay_child_direct >= 0) {
        jec_win_restore_modes();
        return JEC_WIN_REPLAY_AGAIN;
    }
    child_arg = jec_win_is_direct_launch() ?
        JEC_WIN_REPLAY_DIRECT_ARG_W : JEC_WIN_REPLAY_ARG_W;
    n = GetModuleFileNameW(NULL, path, sizeof path / sizeof path[0]);
    if (n == 0) {
        errno = EIO;
        return -1;
    }
    /* 32767 UTF-16 code units including quotes, space, argument and NUL. */
    if (n > 32767 - 4 - wcslen(child_arg)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    arg0 = malloc((n + 3) * sizeof *arg0);
    if (arg0 == NULL) {
        errno = ENOMEM;
        return -1;
    }
    arg0[0] = L'"';
    wmemcpy(arg0 + 1, path, n);
    arg0[n + 1] = L'"';
    arg0[n + 2] = L'\0';
    args[0] = arg0;
    args[1] = child_arg;
    args[2] = NULL;
    if (!SetConsoleCtrlHandler(replay_wait_ctrl, TRUE)) {
        free(arg0);
        errno = EIO;
        return -1;
    }
    do {
        /* Restore original modes between games, including after an abnormal
           child exit. No console reads, writes or mode changes while waiting. */
        jec_win_restore_modes();
        status = _wspawnv(_P_WAIT, path, args);
    } while (status == JEC_WIN_REPLAY_AGAIN);
    saved = errno;
    (void)SetConsoleCtrlHandler(replay_wait_ctrl, FALSE);
    free(arg0);
    if (status == -1) {
        /* Return to UTF-8 before the caller prints a launch diagnostic. */
        jec_win_game_modes();
        errno = saved;
        return -1;
    }
    jec_win_restore_modes();
    return (int)status;
}
#endif
