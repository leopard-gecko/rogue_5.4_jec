#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <wchar.h>
#include "windows.h"
#include "process.h"
#include "jec_win_launch.h"

static const wchar_t *module_path;
static int path_failure, restore_count, spawn_count, game_modes_count;
static int direct, register_failure, repeats, final_status;
static PHANDLER_ROUTINE handler;
static int registered, unregistered;

DWORD GetModuleFileNameW(HMODULE module, wchar_t *out, DWORD capacity)
{
    size_t n;
    assert(module == NULL);
    if (path_failure) return 0;
    n = wcslen(module_path);
    if (n >= capacity) return capacity;
    wmemcpy(out, module_path, n + 1);
    return (DWORD)n;
}
BOOL SetConsoleCtrlHandler(PHANDLER_ROUTINE h, BOOL add)
{
    assert(h);
    if (add) {
        assert(!handler);
        if (register_failure) return FALSE;
        handler = h;
        ++registered;
    } else {
        assert(h == handler);
        handler = NULL;
        ++unregistered;
    }
    return TRUE;
}
int jec_win_is_direct_launch(void) { return direct; }
void jec_win_restore_modes(void) { ++restore_count; }
void jec_win_game_modes(void) { ++game_modes_count; errno=EINTR; }

intptr_t _wspawnv(int mode, const wchar_t *file, const wchar_t *const *argv)
{
    size_t n = wcslen(module_path);
    const wchar_t *arg = direct ? JEC_WIN_REPLAY_DIRECT_ARG_W : JEC_WIN_REPLAY_ARG_W;
    assert(mode == _P_WAIT);  /* Must keep the launching shell waiting. */
    assert(handler && handler(CTRL_C_EVENT) && handler(CTRL_BREAK_EVENT));
    assert(!handler(CTRL_CLOSE_EVENT));
    assert(restore_count == spawn_count + 1);
    assert(wcscmp(file, module_path) == 0);
    assert(argv[0] && argv[1] && !wcscmp(argv[1], arg) && !argv[2]);
    assert(wcslen(argv[0]) == n + 2);
    assert(argv[0][0] == L'"' && argv[0][n + 1] == L'"');
    assert(wmemcmp(argv[0] + 1, module_path, n) == 0);
    ++spawn_count;
    if (spawn_count <= repeats) return JEC_WIN_REPLAY_AGAIN;
    errno = EACCES;
    return final_status;
}
static void reset(const wchar_t *path)
{
    module_path = path;
    restore_count = spawn_count = game_modes_count = registered = unregistered = 0;
    assert(!handler);
    path_failure = register_failure = direct = repeats = 0;
    final_status = -1;
    errno = 0;
}
static void test_path(const wchar_t *path)
{
    reset(path);
    assert(jec_win_replay() == -1);
    assert(restore_count == 1 && spawn_count == 1 && game_modes_count == 1);
    assert(registered == 1 && unregistered == 1 && errno == EACCES);
}
int main(void)
{
    wchar_t *long_path = malloc(32770 * sizeof *long_path);
    size_t limit = 32767 - 4 - wcslen(JEC_WIN_REPLAY_ARG_W), i;
    assert(long_path);
    test_path(L"C:\\Rogue\\rogue.exe");
    test_path(L"C:\\Games\\Rogue 5.4\\rogue.exe");
    test_path(L"C:\\ゲーム フォルダー\\Rogue 5.4\\rogue.exe");
    test_path(L"C:\\Games\\🍎 Rogue\\renamed game.exe");
    test_path(L"\\\\server\\share\\Rogue 5.4\\rogue.exe");
    test_path(L"\\\\?\\C:\\長い フォルダー\\rogue.exe");
    for (i = 0; i < 32769; ++i) long_path[i] = L'x';
    long_path[limit] = L'\0';
    test_path(long_path);
    long_path[limit] = L'x'; long_path[limit+1] = L'\0';
    reset(long_path);
    assert(jec_win_replay() == -1 && errno == ENAMETOOLONG);
    assert(!restore_count && !spawn_count && !game_modes_count && !registered);
    long_path[limit+1] = L'x'; long_path[32769] = L'\0';
    assert(jec_win_replay() == -1 && errno == ENAMETOOLONG);
    path_failure = 1;
    assert(jec_win_replay() == -1 && errno == EIO);
    assert(!restore_count && !spawn_count && !game_modes_count && !registered);
    free(long_path);
    reset(L"C:\\Rogue 5.4\\rogue.exe");
    register_failure = 1;
    assert(jec_win_replay() == -1 && errno == EIO && !spawn_count);
    for (i = 0; i < 2; ++i) {
        reset(L"C:\\ゲーム\\rogue.exe");
        direct = i;
        repeats = 50;
        final_status = 0;
        assert(jec_win_replay() == 0);
        assert(spawn_count == 51 && restore_count == 52 && !game_modes_count);
        assert(registered == 1 && unregistered == 1);
    }
    reset(L"C:\\Rogue 5.4\\rogue.exe");
    repeats = 2;
    final_status = 1;
    assert(jec_win_replay() == 1 && spawn_count == 3 && restore_count == 4);
    reset(L"C:\\Rogue 5.4\\rogue.exe");
    repeats = 2;
    assert(jec_win_replay() == -1 && errno == EACCES);
    assert(spawn_count == 3 && restore_count == 3 && game_modes_count == 1);
    reset(L"C:\\Rogue 5.4\\rogue.exe");
    jec_win_replay_set_child(0);
    assert(jec_win_replay_child_direct() == 0);
    assert(jec_win_replay() == JEC_WIN_REPLAY_AGAIN);
    jec_win_replay_set_child(1);
    assert(jec_win_replay_child_direct() == 1);
    assert(jec_win_replay() == JEC_WIN_REPLAY_AGAIN);
    assert(restore_count == 2 && !spawn_count && !registered);
    puts("PASS: synchronous replay, 50+ repeats without nesting, child statuses, control events, Unicode paths and errors");
    return 0;
}
