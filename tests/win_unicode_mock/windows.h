#ifndef MOCK_WINDOWS_H
#define MOCK_WINDOWS_H
#include <stdint.h>
typedef void *HANDLE;
typedef uint32_t DWORD;
typedef uint16_t WORD;
typedef uint16_t WCHAR;
typedef int BOOL;
#define FALSE 0
#define TRUE 1
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define STD_INPUT_HANDLE ((DWORD)-10)
#define KEY_EVENT 1
#define VK_BACK 8
#define VK_RETURN 13
#define VK_ESCAPE 27
#define VK_PRIOR 33
#define VK_NEXT 34
#define VK_END 35
#define VK_HOME 36
#define VK_LEFT 37
#define VK_UP 38
#define VK_RIGHT 39
#define VK_DOWN 40
#define VK_INSERT 45
#define VK_DELETE 46
#define VK_NUMPAD1 97
#define VK_NUMPAD2 98
#define VK_NUMPAD3 99
#define VK_NUMPAD4 100
#define VK_NUMPAD6 102
#define VK_NUMPAD7 103
#define VK_NUMPAD8 104
#define VK_NUMPAD9 105
#define NUMLOCK_ON 32
#define SHIFT_PRESSED 16
#define VK_PROCESSKEY 229
#define VK_PACKET 231
#define RIGHT_ALT_PRESSED 1
#define LEFT_ALT_PRESSED 2
#define RIGHT_CTRL_PRESSED 4
#define LEFT_CTRL_PRESSED 8
typedef struct {
    BOOL bKeyDown;
    WORD wRepeatCount, wVirtualKeyCode, wVirtualScanCode;
    union { WCHAR UnicodeChar; char AsciiChar; } uChar;
    DWORD dwControlKeyState;
} KEY_EVENT_RECORD;
typedef struct { WORD EventType; union { KEY_EVENT_RECORD KeyEvent; } Event; } INPUT_RECORD;
HANDLE GetStdHandle(DWORD);
BOOL GetConsoleMode(HANDLE, DWORD *);
BOOL ReadConsoleInputW(HANDLE, INPUT_RECORD *, DWORD, DWORD *);
#endif
