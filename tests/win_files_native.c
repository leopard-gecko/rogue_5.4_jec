/* Optional native Windows probe of the actual Unicode file adapter.
 * All writes stay inside a new temporary directory, which is cleaned up.
 * The user can additionally pass one argument: 冒険者⚔🍎.save */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <errno.h>
#include <string.h>
#include "jec_windows.h"
static int utf8(const wchar_t *w, char *s, int n)
{
    return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, w, -1, s, n, NULL, NULL);
}
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr,"FAIL line %d: %s (errno=%d, Win32=%lu)\n",__LINE__,#expr,errno,(unsigned long)GetLastError()); goto done; } } while (0)
int main(void)
{
    static const wchar_t leaf[] = L"\x5192\x967a\x8005\x2694\xd83c\xdf4e.save";
    static const char expected[] = "冒険者⚔🍎.save";
    wchar_t tmp[MAX_PATH], dir[MAX_PATH], wp[MAX_PATH], ws[MAX_PATH];
    char path[4*MAX_PATH] = "", score[4*MAX_PATH] = "", alias[4*MAX_PATH] = "", replacement[4*MAX_PATH] = "", data[4], *env = NULL;
    int fd = -1, other = -1, argc = 0, i, made = 0, rc = 1;
    char **argv = NULL;
    struct stat st;
    DWORD n;
    n = GetTempPathW(MAX_PATH, tmp);
    CHECK(n && n < MAX_PATH);
    CHECK(GetTempFileNameW(tmp,L"rgJ",0,dir));
    CHECK(DeleteFileW(dir));
    CHECK(CreateDirectoryW(dir,NULL));
    made = 1;
    CHECK(wcslen(dir) + wcslen(leaf) + 2 < MAX_PATH);
    swprintf(wp,MAX_PATH,L"%ls\\%ls",dir,leaf);
    swprintf(ws,MAX_PATH,L"%ls\\score.scr",dir);
    CHECK(utf8(wp,path,sizeof path));
    CHECK(utf8(ws,score,sizeof score));
    swprintf(ws,MAX_PATH,L"%ls\\.\\SCORE.scr",dir);
    CHECK(utf8(ws,alias,sizeof alias));
    CHECK(jec_win_same_path(score,alias)); /* nonexistent, case and dot alias */
    CHECK(!jec_win_same_path(path,score));
    swprintf(ws,MAX_PATH,L"%ls\\Score.scr. ",dir);
    CHECK(utf8(ws,alias,sizeof alias));
    CHECK(jec_win_same_path(score,alias));
    swprintf(ws,MAX_PATH,L"%ls\\.\\SCORE.scr",dir);
    CHECK(utf8(ws,alias,sizeof alias));

    fd = jec_win_open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
    CHECK(fd >= 0);
    CHECK(jec_win_regular(fd));
    CHECK(_write(fd,"R\0G",3)==3);
    CHECK(_close(fd)==0); fd = -1;
    CHECK(jec_win_stat(path,&st)==0 && st.st_size==3);
    CHECK(jec_win_open(path,O_WRONLY|O_CREAT|O_EXCL,0600)<0 && errno==EEXIST);
    fd = jec_win_open(path,O_RDONLY);
    CHECK(fd>=0 && jec_win_same_file(fd,fd));
    CHECK(jec_win_open(path,O_RDONLY)<0);
    CHECK(_read(fd,data,3)==3 && memcmp(data,"R\0G",3)==0);
    CHECK(_close(fd)==0); fd=-1;
    /* Merely inspecting a damaged save must not delete it. */
    CHECK(jec_win_stat(path,&st)==0 && st.st_size==3);
    /* Native replacement with Japanese/emoji target and temporary sibling.
       A missing temporary file must leave the old contents untouched. */
    swprintf(ws,MAX_PATH,L"%ls\\replacement.tmp",dir);
    CHECK(utf8(ws,replacement,sizeof replacement));
    fd = jec_win_open(path,O_RDONLY);
    CHECK(fd>=0);
    CHECK(!jec_win_replace_record(replacement,path,&fd));
    if (fd>=0) { _close(fd); fd=-1; }
    CHECK(jec_win_stat(path,&st)==0 && st.st_size==3);
    other = jec_win_open(replacement,O_WRONLY|O_CREAT|O_EXCL,0600);
    CHECK(other>=0 && _write(other,"NEW",3)==3);
    CHECK(_close(other)==0); other=-1;
    fd = jec_win_open(path,O_RDONLY);
    CHECK(fd>=0 && jec_win_replace_record(replacement,path,&fd) && fd==-1);
    CHECK(jec_win_stat(replacement,&st)<0 && errno==ENOENT);
    fd = jec_win_open(path,O_RDONLY);
    CHECK(fd>=0 && _read(fd,data,3)==3 && memcmp(data,"NEW",3)==0);
    CHECK(_close(fd)==0); fd=-1;
    fd = jec_win_open(path,O_RDONLY);
    CHECK(fd>=0);
    other = jec_win_open(score,O_RDWR|O_CREAT,0600);
    CHECK(other>=0 && !jec_win_same_file(fd,other));
    CHECK(jec_win_same_path(score,alias)); /* already open score handle */
    CHECK(jec_win_open(alias,O_WRONLY|O_CREAT|O_EXCL,0600)<0);
    CHECK(!jec_win_same_path(path,score));
    CHECK(jec_win_lock(other) && jec_win_unlock(other));
    CHECK(jec_win_delete_save(fd));
    CHECK(_close(fd)==0); fd=-1;
    CHECK(jec_win_stat(path,&st)<0 && errno==ENOENT);
    CHECK(jec_win_open(score,O_WRONLY|O_CREAT|O_EXCL,0600)<0);
    CHECK(_close(other)==0); other=-1;

    CHECK(SetEnvironmentVariableW(L"ROGUE54_UNICODE_PROBE",leaf));
    env = jec_win_env("ROGUE54_UNICODE_PROBE");
    CHECK(env && strcmp(env,expected)==0);
    argv = jec_win_argv(&argc);
    CHECK(argv && argc>=1);
    if (argc>1) CHECK(argc==2 && strcmp(argv[1],expected)==0);
    puts("PASS: Unicode filename/argv/environment, binary bytes, exclusive open, identity, atomic replacement, lock and handle-based delete");
    rc=0;
done:
    if (fd>=0) _close(fd);
    if (other>=0) _close(other);
    if (*path) jec_win_unlink(path);
    if (*score) jec_win_unlink(score);
    if (*replacement) jec_win_unlink(replacement);
    if (made) RemoveDirectoryW(dir);
    SetEnvironmentVariableW(L"ROGUE54_UNICODE_PROBE",NULL);
    free(env);
    if (argv) { for(i=0;i<argc;i++) free(argv[i]); free(argv); }
    return rc;
}
