#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <locale.h>
#include <wchar.h>
#include "windows.h"
#include "commdlg.h"
#include "conio.h"
#include "jec_win_launch.h"

int Jec_ja, Jec_utf8=1;
static int direct=1, exists=1, checks, keys_read, dialogs, dialog_result;
static int error_console=1, game_modes, waits, resizes;
static DWORD dialog_error;
static const wchar_t *initial_cwd=L"C:\\Current 🍎";
static const wchar_t *cwd;
static int cwd_error, cwd_restore_error;
static const char *default_path="保存🍎.save";
static const wchar_t *picked=L"C:\\Rogue 5.4\\別の🍎.save";
static const wchar_t *keys;
static size_t key_index;
static char selected[80];

static int replay_direct = -1;
int jec_win_replay_child_direct(void) { return replay_direct; }
int jec_win_is_direct_launch(void) { return direct; }
void jec_win_game_modes(void) { ++game_modes; }
int jec_win_wait_direct_launch(void) { ++waits; return direct; }
void jec_win_resize_direct_launch(void) { ++resizes; }
HANDLE GetStdHandle(DWORD which) { assert(which==STD_ERROR_HANDLE); return (HANDLE)1; }
BOOL GetConsoleMode(HANDLE h,DWORD *mode) {
    assert(h==(HANDLE)1); *mode=0; return error_console;
}

int MultiByteToWideChar(unsigned cp, DWORD flags, const char *s, int n,
                        wchar_t *out, int cap)
{
    size_t len;
    assert(cp==CP_UTF8 && flags==MB_ERR_INVALID_CHARS && n==-1);
    len=mbstowcs(NULL,s,0);
    if (len==(size_t)-1) return 0;
    if (!out) return (int)len+1;
    if (cap<=(int)len) return 0;
    mbstowcs(out,s,cap);
    return (int)len+1;
}
int WideCharToMultiByte(unsigned cp, DWORD flags, const wchar_t *s, int n,
                        char *out, int cap, const char *d, BOOL *used)
{
    size_t len;
    assert(cp==CP_UTF8 && flags==WC_ERR_INVALID_CHARS && n==-1 && !d && !used);
    len=wcstombs(NULL,s,0);
    if (len==(size_t)-1) return 0;
    if (!out) return (int)len+1;
    if (cap<=(int)len) return 0;
    wcstombs(out,s,cap);
    return (int)len+1;
}
DWORD GetFileAttributesW(const wchar_t *p)
{
    wchar_t expected[256];
    assert(mbstowcs(expected,default_path,256)!=(size_t)-1);
    assert(wcscmp(p,expected)==0);
    ++checks;
    return exists==1 ? 0 : exists==2 ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
}
DWORD GetCurrentDirectoryW(DWORD cap,wchar_t *out)
{
    DWORD len=wcslen(cwd);
    if (cwd_error) return 0;
    if (!out || cap<=len) return len+1;
    wcscpy(out,cwd);
    return len;
}
BOOL SetCurrentDirectoryW(const wchar_t *path)
{
    assert(!wcscmp(path,initial_cwd));
    if (cwd_restore_error) return 0;
    cwd=initial_cwd;
    return 1;
}
wint_t _getwch(void)
{
    ++keys_read;
    assert(keys && key_index < 30);
    return keys[key_index++];
}
BOOL GetOpenFileNameW(OPENFILENAMEW *dlg)
{
    ++dialogs;
    cwd=L"C:\\DifferentDir"; /* simulate a nonconforming dialog */
    assert(dlg->lStructSize==sizeof *dlg && dlg->nMaxFile==32768);
    assert((dlg->Flags & (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
                          OFN_NOCHANGEDIR | OFN_HIDEREADONLY)) ==
           (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
            OFN_NOCHANGEDIR | OFN_HIDEREADONLY));
    assert(!wcscmp(dlg->lpstrTitle,Jec_ja? L"セーブファイルを選択":L"Select a saved game"));
    if (dialog_result) wcscpy(dlg->lpstrFile,picked);
    return dialog_result;
}
DWORD CommDlgExtendedError(void) { return dialog_error; }

static int start(int argc, const wchar_t *k)
{
    cwd=initial_cwd;
    keys=k; key_index=keys_read=checks=dialogs=waits=resizes=game_modes=0;
    memset(selected,0x55,sizeof selected);
    return jec_win_launch_save(argc,default_path,selected,sizeof selected);
}
int main(void)
{
    int lang;
    wchar_t extended[]={0xe0,L'R',L'Q',0};
    wchar_t long_path[100];
    assert(setlocale(LC_CTYPE,"C.UTF-8") || setlocale(LC_CTYPE,"en_US.UTF-8"));
    assert(start(2,NULL)==JEC_WIN_LAUNCH_NEW && !checks && !keys_read && !waits && !resizes);
    direct=0; assert(start(1,NULL)==JEC_WIN_LAUNCH_NEW && checks==1 && waits==1 && !keys_read && !resizes);
    direct=1; exists=0; assert(start(1,NULL)==JEC_WIN_LAUNCH_NEW && checks==1 && !keys_read && !waits && !resizes);
    exists=2; assert(start(1,NULL)==JEC_WIN_LAUNCH_NEW && checks==1 && !keys_read && !waits && !resizes);
    exists=1; default_path=""; assert(start(1,NULL)==JEC_WIN_LAUNCH_NEW && !checks && !keys_read);
    default_path="保存🍎.save";
    for (lang=0; lang<2; ++lang) {
        Jec_ja=lang;
        assert(start(1,L"R")==JEC_WIN_LAUNCH_DEFAULT && !selected[0] && waits==1 && resizes==1 && game_modes==1);
        assert(start(1,L"r")==JEC_WIN_LAUNCH_DEFAULT);
        assert(start(1,L"\r")==JEC_WIN_LAUNCH_DEFAULT);
        assert(start(1,L"n")==JEC_WIN_LAUNCH_NEW);
        assert(start(1,L"Q")==JEC_WIN_LAUNCH_QUIT);
        assert(start(1,L"\x1b")==JEC_WIN_LAUNCH_QUIT);
        assert(start(1,extended)==JEC_WIN_LAUNCH_QUIT && keys_read==3);
        assert(start(1,L"xq")==JEC_WIN_LAUNCH_QUIT && keys_read==2);
        dialog_result=0; dialog_error=0;
        assert(start(1,L"fR")==JEC_WIN_LAUNCH_DEFAULT && dialogs==1 && !selected[0] && cwd==initial_cwd);
        dialog_error=1;
        assert(start(1,L"fq")==JEC_WIN_LAUNCH_QUIT && dialogs==1);
        dialog_result=1; dialog_error=0;
        assert(start(1,L"F")==JEC_WIN_LAUNCH_OTHER && dialogs==1);
        assert(!strcmp(selected,"C:\\Rogue 5.4\\別の🍎.save") && cwd==initial_cwd);
        wmemset(long_path,L'界',99); long_path[99]=0;
        picked=long_path;
        assert(start(1,L"fn")==JEC_WIN_LAUNCH_NEW && dialogs==1 && !selected[0]);
        wmemset(long_path,L'x',79); long_path[79]=0;
        assert(start(1,L"f")==JEC_WIN_LAUNCH_OTHER && strlen(selected)==79);
        long_path[79]=L'x'; long_path[80]=0;
        assert(start(1,L"fq")==JEC_WIN_LAUNCH_QUIT && !selected[0]);
        cwd_error=1;
        assert(start(1,L"fq")==JEC_WIN_LAUNCH_QUIT && !dialogs);
        cwd_error=0; cwd_restore_error=1;
        assert(start(1,L"f")==JEC_WIN_LAUNCH_ERROR && dialogs==1);
        cwd_restore_error=0;
        picked=L"C:\\Rogue 5.4\\別の🍎.save";
    }
    default_path="rogue.save"; Jec_ja=0;
    assert(start(1,L"R")==JEC_WIN_LAUNCH_DEFAULT && checks==1);
    default_path="C:\\Games\\custom.save"; Jec_ja=0;
    assert(start(1,L"R")==JEC_WIN_LAUNCH_DEFAULT && checks==1);
    /* Error prompt: only a direct launch with real console stderr.
       Ordinary/extended keys are ignored until Enter (or EOF). */
    direct=0; keys=NULL; keys_read=game_modes=0;
    jec_win_pause_error(); assert(!keys_read && !game_modes);
    direct=1; error_console=0;
    jec_win_pause_error(); assert(!keys_read && !game_modes);
    error_console=1;
    for (lang=0;lang<2;++lang) {
        wchar_t input[]={L'x',0xe0,L'Q',L'\r',0};
        wchar_t eof[]={ (wchar_t)WEOF, 0 };
        Jec_ja=lang; keys=input; key_index=keys_read=game_modes=0;
        jec_win_pause_error(); assert(keys_read==4 && game_modes==1);
        keys=input; key_index=keys_read=game_modes=0;
        jec_win_pause_record_error(1); assert(keys_read==4 && game_modes==1);
        keys=eof; key_index=keys_read=game_modes=0;
        jec_win_pause_error(); assert(keys_read==1 && game_modes==1);
    }
    /* A supervised direct-launch child is no longer the sole process but
       should retain its original direct-launch diagnostic behavior. */
    direct=0; replay_direct=1; keys=L"\r"; key_index=keys_read=game_modes=0;
    jec_win_pause_error(); assert(keys_read==1 && game_modes==1);
    direct=1; replay_direct=0; keys=NULL; keys_read=game_modes=0;
    jec_win_pause_error(); assert(!keys_read && !game_modes);
    puts("PASS: launch menu, arguments, path, selection, cancel, Unicode, limits, extended keys, language and error wait policy");
    return 0;
}
