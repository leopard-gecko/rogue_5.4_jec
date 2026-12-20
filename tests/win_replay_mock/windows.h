#ifndef WIN_REPLAY_MOCK_WINDOWS_H
#define WIN_REPLAY_MOCK_WINDOWS_H
#include <wchar.h>
typedef unsigned long DWORD;
typedef void *HMODULE;
typedef int BOOL;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define CTRL_C_EVENT 0
#define CTRL_BREAK_EVENT 1
#define CTRL_CLOSE_EVENT 2
typedef BOOL (WINAPI *PHANDLER_ROUTINE)(DWORD);
DWORD GetModuleFileNameW(HMODULE, wchar_t *, DWORD);
BOOL SetConsoleCtrlHandler(PHANDLER_ROUTINE, BOOL);
#endif
