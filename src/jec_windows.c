/* Windows services for the 5.4 JEC port. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <conio.h>
#undef MOUSE_MOVED
#include <curses.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <errno.h>
#include <string.h>
#include <process.h>
#include <wchar.h>
#include <limits.h>
#include "jec_win_console.h"

static HANDLE handle_of(int fd)
{
    return fd < 0 ? INVALID_HANDLE_VALUE : (HANDLE)_get_osfhandle(fd);
}

static void win_error(void)
{
    switch (GetLastError()) {
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: errno = ENOENT; break;
    case ERROR_FILE_EXISTS: case ERROR_ALREADY_EXISTS: errno = EEXIST; break;
    case ERROR_INVALID_NAME: errno = EINVAL; break;
    default: errno = EACCES; break;
    }
}

static wchar_t *wide_path(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
    wchar_t *w;
    if (!n) { errno = EINVAL; return NULL; }
    w = malloc(n * sizeof *w);
    if (!w) { errno = ENOMEM; return NULL; }
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, w, n)) {
        free(w); errno = EINVAL; return NULL;
    }
    return w;
}

/* Use file-handle identity instead of the CRT's st_ino (always zero).
 * Refuse directories, devices, reparse points and multiple hard links.
 * Inheritance is disabled so a spawned shell cannot retain a score lock. */
int jec_win_regular(int fd)
{
    BY_HANDLE_FILE_INFORMATION info;
    HANDLE h = handle_of(fd);
    return h != INVALID_HANDLE_VALUE && GetFileType(h) == FILE_TYPE_DISK &&
        GetFileInformationByHandle(h, &info) && info.nNumberOfLinks == 1 &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

int jec_win_same_file(int a, int b)
{
    BY_HANDLE_FILE_INFORMATION i, j;
    if (a < 0 || b < 0 ||
        !GetFileInformationByHandle(handle_of(a), &i) ||
        !GetFileInformationByHandle(handle_of(b), &j)) return 0;
    return i.dwVolumeSerialNumber == j.dwVolumeSerialNumber &&
        i.nFileIndexHigh == j.nFileIndexHigh && i.nFileIndexLow == j.nFileIndexLow;
}

/* Resolve Win32 path aliases without creating or modifying a file.
 * Attribute-only handles can coexist with the game's open file handles.
 * Resolve the parent for nonexistent destinations (directory junctions).
 */
static HANDLE path_handle(const wchar_t *path)
{
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return INVALID_HANDLE_VALUE;
    return CreateFileW(path, FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
}

static wchar_t *final_path(const wchar_t *path)
{
    HANDLE h = path_handle(path);
    DWORD n, got;
    wchar_t *out = NULL;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    n = GetFinalPathNameByHandleW(h, NULL, 0, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (n && (out = malloc((size_t)n * sizeof *out)) != NULL) {
        got = GetFinalPathNameByHandleW(h, out, n, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        if (!got || got >= n) { free(out); out = NULL; }
    }
    CloseHandle(h);
    return out;
}

static wchar_t *canonical_path(const wchar_t *path)
{
    DWORD n, got;
    wchar_t *full, *leaf, *end, *parent, *resolved, *base;
    size_t len;
    n = GetFullPathNameW(path, 0, NULL, NULL);
    if (!n || !(full = malloc((size_t)n * sizeof *full))) return NULL;
    got = GetFullPathNameW(path, n, full, &leaf);
    if (!got || got >= n) { free(full); return NULL; }
    resolved = final_path(full);
    if (resolved) { free(full); return resolved; }
    if (!leaf || !*leaf) return full;

    /* Ordinary Win32 filenames ignore trailing dots/spaces on the leaf.
       Extended-length paths deliberately do not. */
    if (wcsncmp(full, L"\\\\?\\", 4) != 0) {
        end = leaf + wcslen(leaf);
        while (end > leaf && (end[-1] == L'.' || end[-1] == L' ')) *--end = 0;
    }
    base = _wcsdup(leaf);
    if (!base) return full;
    *leaf = 0; /* includes the separating backslash, even for a drive root */
    parent = final_path(full);
    if (!parent && leaf > full + 1 && leaf[-2] != L':') {
        /* CreateFileW may reject a non-root directory with a trailing
           separator. Try without it, preserving the original spelling. */
        wchar_t sep = leaf[-1];
        leaf[-1] = 0;
        parent = final_path(full);
        leaf[-1] = sep;
    }
    if (!parent) {
        wcscpy(leaf, base);
        free(base);
        return full;
    }
    len = wcslen(parent) + wcslen(base) + 2;
    resolved = malloc(len * sizeof *resolved);
    if (resolved) {
        wcscpy(resolved, parent);
        if (*parent && parent[wcslen(parent)-1] != L'\\') wcscat(resolved, L"\\");
        wcscat(resolved, base);
        free(full);
    } else {
        wcscpy(leaf, base);
        resolved = full;
    }
    free(base);
    free(parent);
    return resolved;
}

int jec_win_same_path(const char *a, const char *b)
{
    wchar_t *wa = wide_path(a), *wb = wide_path(b), *pa = NULL, *pb = NULL;
    HANDLE ha, hb;
    BY_HANDLE_FILE_INFORMATION ia, ib;
    int same = 0;
    if (wa && wb) {
        ha = path_handle(wa);
        hb = path_handle(wb);
        if (ha != INVALID_HANDLE_VALUE && hb != INVALID_HANDLE_VALUE &&
            GetFileInformationByHandle(ha, &ia) && GetFileInformationByHandle(hb, &ib))
            same = ia.dwVolumeSerialNumber == ib.dwVolumeSerialNumber &&
                   ia.nFileIndexHigh == ib.nFileIndexHigh &&
                   ia.nFileIndexLow == ib.nFileIndexLow;
        if (ha != INVALID_HANDLE_VALUE) CloseHandle(ha);
        if (hb != INVALID_HANDLE_VALUE) CloseHandle(hb);
        if (!same) {
            pa = canonical_path(wa);
            pb = canonical_path(wb);
            same = pa && pb && CompareStringOrdinal(pa, -1, pb, -1, TRUE) == CSTR_EQUAL;
        }
    }
    free(pa); free(pb); free(wa); free(wb);
    return same;
}

int jec_win_open(const char *path, int flags, ...)
{
    wchar_t *w;
    DWORD access, disposition, share;
    HANDLE h;
    int fd;
    if (!strcmp(path, "/dev/null")) return _open("NUL", flags | _O_BINARY);
    w = wide_path(path);
    if (!w) return -1;
    access = (flags & O_RDWR) ? GENERIC_READ | GENERIC_WRITE :
        (flags & O_WRONLY) ? GENERIC_WRITE : GENERIC_READ;
    /* A restore may remove its own file only after replay verifies it.
       A failed restore leaves the source untouched; no CRT read-only flag. */
    access |= FILE_READ_ATTRIBUTES;
    if (!(flags & (O_WRONLY | O_RDWR))) access |= DELETE;
    /* Score handles can coexist under LockFileEx. Save/record handles
       are exclusive, so two processes cannot resume the same save. */
    share = (flags & O_RDWR) ? FILE_SHARE_READ | FILE_SHARE_WRITE : 0;
    /* No truncation at open: record output checks identity first. */
    disposition = (flags & O_CREAT) ?
        ((flags & O_EXCL) ? CREATE_NEW : OPEN_ALWAYS) : OPEN_EXISTING;
    h = CreateFileW(w, access, share, NULL, disposition,
                    FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE) { win_error(); free(w); return -1; }
    free(w);
    fd = _open_osfhandle((intptr_t)h, (flags & (O_WRONLY | O_RDWR)) |
                         _O_BINARY | _O_NOINHERIT);
    if (fd < 0) { CloseHandle(h); return -1; }
    if (!jec_win_regular(fd)) {
        _close(fd); errno = EACCES; return -1;
    }
    return fd;
}

int jec_win_stat(const char *path, struct stat *st)
{
    wchar_t *w = wide_path(path);
    DWORD attr;
    int rc;
    struct _stat64 native;
    if (!w) return -1;
    attr = GetFileAttributesW(w);
    if (attr == INVALID_FILE_ATTRIBUTES) { win_error(); free(w); return -1; }
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) { free(w); errno = EACCES; return -1; }
    rc = _wstat64(w, &native);
    free(w);
    if (rc < 0) return rc;
    /* Do not pass struct stat to the incompatible _wstat64i32 API. */
    memset(st, 0, sizeof *st);
    st->st_dev = native.st_dev;
    st->st_ino = native.st_ino;
    st->st_mode = native.st_mode;
    st->st_nlink = native.st_nlink;
    st->st_uid = native.st_uid;
    st->st_gid = native.st_gid;
    st->st_rdev = native.st_rdev;
    st->st_size = native.st_size > LONG_MAX ? LONG_MAX : (long)native.st_size;
    st->st_atime = native.st_atime;
    st->st_mtime = native.st_mtime;
    st->st_ctime = native.st_ctime;
    return 0;
}

int jec_win_unlink(const char *path)
{
    wchar_t *w = wide_path(path);
    DWORD attr;
    int rc = -1;
    if (!w) return -1;
    attr = GetFileAttributesW(w);
    if (attr == INVALID_FILE_ATTRIBUTES) win_error();
    else if (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) errno = EACCES;
    else if (DeleteFileW(w)) rc = 0;
    else win_error();
    free(w);
    return rc;
}

/* Delete the exact file replayed, not a replacement at the same pathname. */
int jec_win_delete_save(int fd)
{
    FILE_DISPOSITION_INFO info;
    if (!jec_win_regular(fd)) return 0;
    info.DeleteFile = TRUE;
    return SetFileInformationByHandle(handle_of(fd), FileDispositionInfo,
                                      &info, sizeof info) != 0;
}

/* The existing record was read with an exclusive handle. Check that the
 * path still identifies that file; close the exclusive handle immediately
 * before the Unicode same-volume replacement. MoveFileExW never truncates
 * the old file and does not copy across volumes without COPY_ALLOWED. */
int jec_win_replace_record(const char *temp, const char *path, int *previous)
{
    wchar_t *wt = wide_path(temp), *wp = wide_path(path);
    HANDLE at_path = INVALID_HANDLE_VALUE;
    BY_HANDLE_FILE_INFORMATION old, now;
    DWORD attr;
    int rc = 0;
    if (!wt || !wp || !jec_win_regular(*previous)) goto done;
    attr = GetFileAttributesW(wp);
    if (attr == INVALID_FILE_ATTRIBUTES ||
        (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
        goto done;
    at_path = path_handle(wp);
    if (at_path == INVALID_HANDLE_VALUE ||
        !GetFileInformationByHandle(handle_of(*previous), &old) ||
        !GetFileInformationByHandle(at_path, &now) ||
        old.dwVolumeSerialNumber != now.dwVolumeSerialNumber ||
        old.nFileIndexHigh != now.nFileIndexHigh ||
        old.nFileIndexLow != now.nFileIndexLow || now.nNumberOfLinks != 1)
        goto done;
    CloseHandle(at_path); at_path = INVALID_HANDLE_VALUE;
    if (_close(*previous) != 0) { *previous = -1; goto done; }
    *previous = -1;
    if (MoveFileExW(wt, wp, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        rc = 1;
    else
        win_error();
done:
    if (at_path != INVALID_HANDLE_VALUE) CloseHandle(at_path);
    free(wt); free(wp);
    return rc;
}

int jec_win_lock(int fd)
{
    OVERLAPPED ov;
    DWORD start = GetTickCount();
    HANDLE h = handle_of(fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        memset(&ov, 0, sizeof ov);
        if (LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                       0, MAXDWORD, MAXDWORD, &ov)) return 1;
        if (GetLastError() != ERROR_LOCK_VIOLATION) return 0;
        Sleep(50);
    } while (GetTickCount() - start < 10000);
    return 0;
}

int jec_win_unlock(int fd)
{
    OVERLAPPED ov;
    memset(&ov, 0, sizeof ov);
    return UnlockFileEx(handle_of(fd), 0, MAXDWORD, MAXDWORD, &ov) != 0;
}

int jec_win_setenv(const char *name, const char *value, int overwrite)
{
    if (!overwrite && getenv(name)) return 0;
    return _putenv_s(name, value);
}

const char *jec_win_username(void)
{
    static char user[1024];
    wchar_t name[257];
    DWORD n = sizeof name / sizeof name[0];
    if (GetUserNameW(name, &n) &&
        WideCharToMultiByte(CP_UTF8, 0, name, -1, user, sizeof user, NULL, NULL))
        return user;
    return "player";
}

int jec_win_uid(void)
{
    /* No Unix UID on Windows; use the account name for the legacy
       one-score-per-player option. ALLSCORES is still the default. */
    const unsigned char *p = (const unsigned char *)jec_win_username();
    unsigned h = 2166136261U;
    while (*p) h = (h ^ *p++) * 16777619U;
    return h & 0xffff;
}

/* Unicode command line/ROGUEOPTS, independent of the ANSI code page. */
static char *to_utf8(const wchar_t *wide)
{
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1,
                                NULL, 0, NULL, NULL);
    char *s;
    if (n <= 0) return NULL;
    s = malloc(n);
    if (!s) return NULL;
    if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide, -1,
                             s, n, NULL, NULL)) { free(s); return NULL; }
    return s;
}
char **jec_win_argv(int *argc)
{
    wchar_t **wide = CommandLineToArgvW(GetCommandLineW(), argc);
    char **result;
    int i;
    if (!wide) return NULL;
    result = calloc(*argc + 1, sizeof *result);
    if (!result) { LocalFree(wide); return NULL; }
    for (i = 0; i < *argc; ++i)
        if (!(result[i] = to_utf8(wide[i]))) {
            while (i) free(result[--i]);
            free(result); LocalFree(wide); return NULL;
        }
    LocalFree(wide);
    return result;
}
char *jec_win_env(const char *name)
{
    wchar_t *wname = wide_path(name);
    wchar_t *value;
    DWORD n;
    char *s;
    if (!wname) return NULL;
    n = GetEnvironmentVariableW(wname, NULL, 0);
    if (!n) { free(wname); return NULL; }
    value = malloc(n * sizeof *value);
    if (!value) { free(wname); return NULL; }
    { DWORD got = GetEnvironmentVariableW(wname, value, n);
    if (!got || got >= n) {
        free(wname); free(value); return NULL;
    } }
    free(wname);
    s = to_utf8(value);
    free(value);
    return s;
}

int jec_win_japanese(void)
{
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_JAPANESE;
}

void jec_win_sleep(int milliseconds) { Sleep((DWORD)milliseconds); }

void jec_win_shell(void)
{
    const wchar_t *cmd = _wgetenv(L"COMSPEC");
    if (!cmd || !*cmd) cmd = L"cmd.exe";
    jec_win_restore_modes();
    if (_wspawnlp(_P_WAIT, cmd, cmd, NULL) < 0) perror("COMSPEC");
    /* The child may change the console modes. Read the return prompt in
       the original input mode, then restore the UTF-8 game code pages. */
    jec_win_restore_modes();
    jec_win_game_modes();
}
char *jec_win_getpass(const char *prompt)
{
    static char pw[128];
    int c, n = 0;
    fputs(prompt, stdout); fflush(stdout);
    while ((c = _getch()) != '\r' && c != '\n') {
        if (c == 27 || c == 3 || c == EOF) return NULL;
        if (c == '\b') { if (n) --n; }
        else if (c == 0 || c == 0xe0) (void)_getch();
        else if (n < (int)sizeof pw - 1) pw[n++] = (char)c;
    }
    pw[n] = 0; putchar('\n'); return pw;
}
#endif
