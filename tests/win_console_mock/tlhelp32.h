#include "windows.h"
#define TH32CS_SNAPPROCESS 2
typedef struct { DWORD dwSize,th32ProcessID,th32ParentProcessID; wchar_t szExeFile[260]; } PROCESSENTRY32W;
HANDLE CreateToolhelp32Snapshot(DWORD,DWORD);
BOOL Process32FirstW(HANDLE,PROCESSENTRY32W *);
BOOL Process32NextW(HANDLE,PROCESSENTRY32W *);
