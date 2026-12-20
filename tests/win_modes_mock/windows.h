#ifndef MOCK_WINDOWS_H
#define MOCK_WINDOWS_H
#include <stdint.h>
typedef void *HANDLE;
typedef unsigned int UINT;
typedef unsigned long DWORD;
typedef int BOOL;
#define STD_INPUT_HANDLE 0
#define STD_OUTPUT_HANDLE 1
#define ENABLE_PROCESSED_OUTPUT 1
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 4
#define CP_UTF8 65001
HANDLE GetStdHandle(int);
BOOL GetConsoleMode(HANDLE,DWORD *);
BOOL SetConsoleMode(HANDLE,DWORD);
UINT GetConsoleCP(void);
UINT GetConsoleOutputCP(void);
BOOL SetConsoleCP(UINT);
BOOL SetConsoleOutputCP(UINT);
int _putenv_s(const char *, const char *);
#endif
