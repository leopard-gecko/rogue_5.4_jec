/* Native Windows process/argument probe using the game's replay function.
 * Run from a path containing spaces and Japanese characters. Two children
 * verify that the original supervisor is still alive. The first requests
 * one more replay; the second ends normally. No game input is needed.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "../windows/jec_win_launch.h"

void jec_win_restore_modes(void) {}
void jec_win_game_modes(void) {}
int jec_win_is_direct_launch(void) { return 0; }

int main(void)
{
    int argc = 0, result;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const wchar_t *owner = _wgetenv(L"ROGUE54_REPLAY_PROBE_OWNER");
    DWORD pid = GetCurrentProcessId();
    wchar_t event_name[100], pid_string[20];
    HANDLE e;
    if (!argv) return 1;
    if (argc == 2 && !wcscmp(argv[1], JEC_WIN_REPLAY_ARG_W)) {
        wchar_t path[32768];
        DWORD n = GetModuleFileNameW(NULL, path, sizeof path / sizeof path[0]);
        HANDLE parent;
        if (!owner || !n || n >= sizeof path / sizeof path[0] ||
            wcscmp(argv[0], path) != 0) goto fail;
        parent = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)wcstoul(owner, NULL, 10));
        if (!parent) goto fail;
        result = WaitForSingleObject(parent, 0) == WAIT_TIMEOUT;
        CloseHandle(parent);
        if (!result) goto fail;
        swprintf(event_name, sizeof event_name / sizeof event_name[0],
                 L"Local\\Rogue54ReplayProbe_%ls", owner);
        e = OpenEventW(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, event_name);
        if (!e) goto fail;
        result = WaitForSingleObject(e, 0);
        LocalFree(argv);
        if (result == WAIT_TIMEOUT) {
            if (!SetEvent(e)) { CloseHandle(e); return 1; }
            CloseHandle(e);
            puts("PASS: first child: original process alive, quoted path");
            jec_win_replay_set_child(0);
            return jec_win_replay();
        }
        CloseHandle(e);
        if (result != WAIT_OBJECT_0) return 1;
        puts("PASS: second child: original process still alive");
        return 0;
    }
    LocalFree(argv);
    swprintf(pid_string, sizeof pid_string / sizeof pid_string[0], L"%lu", (unsigned long)pid);
    swprintf(event_name, sizeof event_name / sizeof event_name[0],
             L"Local\\Rogue54ReplayProbe_%ls", pid_string);
    e = CreateEventW(NULL, TRUE, FALSE, event_name);
    if (!e) return 1;
    if (_wputenv_s(L"ROGUE54_REPLAY_PROBE_OWNER", pid_string) != 0) {
        CloseHandle(e); return 1;
    }
    result = jec_win_replay();
    if (result == -1) perror("replay");
    if (result == 0 && WaitForSingleObject(e, 0) == WAIT_OBJECT_0) {
        CloseHandle(e);
        puts("PASS: supervisor returned only after the final child");
        return 0;
    }
    CloseHandle(e);
    return 1;
fail:
    LocalFree(argv);
    fputs("FAIL: replay command line or supervisor lifetime\n", stderr);
    return 1;
}
