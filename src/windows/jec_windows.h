/* Windows portability layer. No Win32 headers in gameplay source. */
#ifndef JEC_WINDOWS_H
#define JEC_WINDOWS_H
#ifdef _WIN32
#include <stdlib.h>
#include <stdio.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <io.h>
#include <process.h>
#include <signal.h>
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
int jec_win_open(const char *, int, ...);
int jec_win_stat(const char *, struct stat *);
int jec_win_unlink(const char *);
int jec_win_same_file(int, int);
int jec_win_same_path(const char *, const char *);
int jec_win_regular(int);
int jec_win_lock(int);
int jec_win_unlock(int);
int jec_win_delete_save(int);
int jec_win_replace_record(const char *, const char *, int *);
int jec_win_setenv(const char *, const char *, int);
const char *jec_win_username(void);
int jec_win_japanese(void);
void jec_win_init(void);
char **jec_win_argv(int *);
char *jec_win_env(const char *);
void jec_win_sleep(int);
int jec_win_read_byte(void);
int jec_win_read_text_byte(void);
void jec_win_flush_bytes(void);
void jec_win_shell(void);
int jec_win_replay(void);
int jec_win_uid(void);
char *jec_win_getpass(const char *);
char *xcrypt(const char *, const char *);
#define setenv jec_win_setenv
#define open jec_win_open
#define stat(path, st) jec_win_stat(path, st)
#define lstat(path, st) jec_win_stat(path, st)
#define unlink jec_win_unlink
#define getuid jec_win_uid
#define getpass jec_win_getpass
#define crypt xcrypt
#endif
#endif
