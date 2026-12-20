#include "windows.h"
typedef struct {
    DWORD lStructSize;
    const wchar_t *lpstrFilter;
    wchar_t *lpstrFile;
    DWORD nMaxFile, Flags;
    const wchar_t *lpstrTitle;
} OPENFILENAMEW;
#define OFN_FILEMUSTEXIST 0x1000
#define OFN_PATHMUSTEXIST 0x0800
#define OFN_NOCHANGEDIR 8
#define OFN_HIDEREADONLY 4
BOOL GetOpenFileNameW(OPENFILENAMEW *);
DWORD CommDlgExtendedError(void);
