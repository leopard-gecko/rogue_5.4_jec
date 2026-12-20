/* Pre-curses Windows start menu. Based on the 5.4.5 JEC launch menu.
 * Only selection happens here; all save loading remains in restore().
 */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <conio.h>
#undef MOUSE_MOVED
#include <curses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "jec_language.h"
#include "jec_win_console.h"
#include "jec_win_launch.h"

static int
save_exists(const char *path)
{
    int n;
    DWORD flags;
    wchar_t *wide;
    if (!path || !*path) return 0;
    n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    if (n <= 0) return 0;
    wide = malloc((size_t)n * sizeof *wide);
    if (!wide) return 0;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, n)) {
        free(wide);
        return 0;
    }
    flags = GetFileAttributesW(wide);
    free(wide);
    return flags != INVALID_FILE_ATTRIBUTES && !(flags & FILE_ATTRIBUTE_DIRECTORY);
}

/* Full UTF-16 selection, converted only if it fits the game's existing
 * byte limit. OFN_NOCHANGEDIR keeps relative save/score paths unchanged.
 * A failed dialog or cancelled selection must not enter restore().
 */
static int
choose_save(char *selected, size_t capacity)
{
    OPENFILENAMEW dlg;
    wchar_t *buffer, *cwd;
    DWORD cwd_size, cwd_len;
    int n, result, selected_ok = 0;
    static const wchar_t filters[] =
        L"Saved games (*.save)\0*.save\0All files (*.*)\0*.*\0";
    buffer = calloc(32768, sizeof *buffer);
    if (!buffer) {
        puts(JSTR("ファイル選択に必要なメモリが不足しています。",
                  "Not enough memory to select a file."));
        return 0;
    }
    /* Do not rely solely on OFN_NOCHANGEDIR: explicitly protect the
       working directory even if a shell dialog changes it. */
    cwd_size = GetCurrentDirectoryW(0, NULL);
    cwd = cwd_size ? malloc((size_t)cwd_size * sizeof *cwd) : NULL;
    cwd_len = cwd ? GetCurrentDirectoryW(cwd_size, cwd) : 0;
    if (!cwd_len || cwd_len >= cwd_size) {
        puts(JSTR("現在のフォルダーを確認できませんでした。",
                  "Could not determine the current directory."));
        free(cwd);
        free(buffer);
        return 0;
    }
    memset(&dlg, 0, sizeof dlg);
    dlg.lStructSize = sizeof dlg;
    dlg.lpstrFilter = filters;
    dlg.lpstrFile = buffer;
    dlg.nMaxFile = 32768;
    dlg.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
                OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    dlg.lpstrTitle = Jec_ja ? L"セーブファイルを選択" : L"Select a saved game";
    result = GetOpenFileNameW(&dlg);
    /* The dialog error must be collected before other Win32 calls. */
    {
        DWORD error = result ? 0 : CommDlgExtendedError();
        if (!SetCurrentDirectoryW(cwd)) {
            puts(JSTR("元のフォルダーに戻れませんでした。",
                      "Could not restore the working directory."));
            free(cwd);
            free(buffer);
            return -1; /* Never start a game using a different directory. */
        }
        free(cwd);
        if (error)
            puts(JSTR("ファイル選択画面を開けませんでした。",
                      "Could not open the file selection dialog."));
    }
    if (result) {
        n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, buffer,
                                -1, NULL, 0, NULL, NULL);
        if (n > 1 && (size_t)n <= capacity &&
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, buffer,
                                -1, selected, n, NULL, NULL))
            selected_ok = 1;
        else
            puts(JSTR("セーブファイルのパスが長すぎるか不正です。",
                      "Save file path is too long or invalid."));
    }
    free(buffer);
    if (!selected_ok && capacity) selected[0] = '\0';
    return selected_ok;
}

int
jec_win_launch_save(int original_argc, const char *default_path,
                    char *selected, size_t capacity)
{
    int c, result;
    /* Explicit arguments, including the replay-child argument, always bypass it. */
    if (capacity) selected[0] = '\0';
    if (original_argc != 1 || !save_exists(default_path) ||
        !jec_win_wait_direct_launch())
        return JEC_WIN_LAUNCH_NEW;

    /* The console may only now have been attached. */
    jec_win_game_modes();
    jec_win_resize_direct_launch();
    for (;;) {
        printf("\n                 Rogue 5.4\n\n");
        printf("%s\n\n", JSTR("セーブした冒険が見つかりました。",
                              "A saved adventure was found."));
        printf("[R/Enter] %s\n", JSTR("セーブした冒険を再開する",
                                      "Resume saved adventure"));
        printf("[N]       %s\n", JSTR("新しい冒険を始める",
                                      "Start a new adventure"));
        printf("[F]       %s\n", JSTR("別のセーブファイルを選ぶ",
                                      "Choose another save file"));
        printf("[Q]       %s\n\n", JSTR("終了する", "Quit"));
        fputs(JSTR("キーを押してください: ", "Press a key: "), stdout);
        fflush(stdout);
        c = _getwch();
        if (c == 0 || c == 0xe0) {
            (void)_getwch(); /* consume extended key's scan code */
            continue;
        }
        putchar('\n');
        if (c == 'r' || c == 'R' || c == '\r' || c == '\n')
            return JEC_WIN_LAUNCH_DEFAULT;
        if (c == 'n' || c == 'N')
            return JEC_WIN_LAUNCH_NEW;
        if (c == 'q' || c == 'Q' || c == 27 || c == (int)WEOF || c == EOF)
            return JEC_WIN_LAUNCH_QUIT;
        if (c == 'f' || c == 'F') {
            result = choose_save(selected, capacity);
            if (result < 0) return JEC_WIN_LAUNCH_ERROR;
            if (result) return JEC_WIN_LAUNCH_OTHER;
        }
    }
}
/* Ordinary error exits only, never normal quits, successful saves or signal
 * handlers. Check stderr too: do not wait with redirected diagnostics.
 * This matches the 5.4.5 JEC fatal-error prompt, before the window closes.
 */
static void
pause_diagnostic(int replay)
{
    DWORD mode;
    int c, direct = jec_win_replay_child_direct();
    fflush(stdout);
    fflush(stderr);
    if (!(direct < 0 ? jec_win_is_direct_launch() : direct) ||
        !GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode))
        return;
    /* Replay may already have restored the old console code pages. */
    jec_win_game_modes();
    fputs(replay ? JSTR("［リターンを押すと再プレイします］",
                         "[Press Enter to replay]") :
                   JSTR("［リターンを押すと終了します］",
                         "[Press Enter to exit]"), stderr);
    fflush(stderr);
    for (;;) {
        c = _getwch();
        if (c == '\r' || c == '\n' || c == (int)WEOF || c == EOF)
            break;
        if (c == 0 || c == 0xe0) {
            c = _getwch();
            if (c == (int)WEOF || c == EOF) break;
        }
    }
    fputc('\n', stderr);
    fflush(stderr);
}

void jec_win_pause_error(void) { pause_diagnostic(0); }
void jec_win_pause_record_error(int replay) { pause_diagnostic(replay); }
#endif
