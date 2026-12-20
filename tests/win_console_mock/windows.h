#ifndef MOCK_WINDOWS_H
#define MOCK_WINDOWS_H
#include <wchar.h>
#include <stddef.h>
#include <stdint.h>
typedef void *HANDLE;
typedef void *HWND;
typedef unsigned long DWORD;
typedef short SHORT;
typedef int BOOL;
typedef struct { SHORT X,Y; } COORD;
typedef struct { SHORT Left,Top,Right,Bottom; } SMALL_RECT;
typedef struct { COORD dwSize; SMALL_RECT srWindow; } CONSOLE_SCREEN_BUFFER_INFO;
typedef struct { DWORD FileNameLength; wchar_t FileName[1]; } FILE_NAME_INFO;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define STD_INPUT_HANDLE 0
#define STD_OUTPUT_HANDLE 1
#define ENABLE_PROCESSED_OUTPUT 1
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 4
#define FILE_TYPE_DISK 1
#define FILE_TYPE_CHAR 2
#define FILE_TYPE_PIPE 3
#define FileNameInfo 2
#define TRUE 1
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
HANDLE GetStdHandle(int);
BOOL GetConsoleMode(HANDLE,DWORD *);
BOOL SetConsoleMode(HANDLE,DWORD);
DWORD GetFileType(HANDLE);
BOOL GetFileInformationByHandleEx(HANDLE,int,void *,DWORD);
BOOL WriteFile(HANDLE,const void *,DWORD,DWORD *,void *);
DWORD GetCurrentProcessId(void);
DWORD GetConsoleProcessList(DWORD *,DWORD);
BOOL GetConsoleScreenBufferInfo(HANDLE,CONSOLE_SCREEN_BUFFER_INFO *);
BOOL SetConsoleCursorPosition(HANDLE,COORD);
COORD GetLargestConsoleWindowSize(HANDLE);
BOOL SetConsoleWindowInfo(HANDLE,BOOL,const SMALL_RECT *);
BOOL SetConsoleScreenBufferSize(HANDLE,COORD);
HWND GetConsoleWindow(void);
BOOL IsWindowVisible(HWND);
void Sleep(DWORD);
BOOL CloseHandle(HANDLE);
int lstrcmpiW(const wchar_t *,const wchar_t *);
#endif
