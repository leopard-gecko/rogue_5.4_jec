#ifndef MOCK_WINDOWS_H
#define MOCK_WINDOWS_H
#include <wchar.h>
typedef unsigned long DWORD;
typedef int BOOL;
typedef void *HANDLE;
#define STD_ERROR_HANDLE ((DWORD)-12)
HANDLE GetStdHandle(DWORD);
BOOL GetConsoleMode(HANDLE,DWORD *);
#define CP_UTF8 65001
#define MB_ERR_INVALID_CHARS 8
#define WC_ERR_INVALID_CHARS 128
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define FILE_ATTRIBUTE_DIRECTORY 16
int MultiByteToWideChar(unsigned, DWORD, const char *, int, wchar_t *, int);
int WideCharToMultiByte(unsigned, DWORD, const wchar_t *, int, char *, int, const char *, BOOL *);
DWORD GetFileAttributesW(const wchar_t *);
DWORD GetCurrentDirectoryW(DWORD,wchar_t *);
BOOL SetCurrentDirectoryW(const wchar_t *);
#endif
