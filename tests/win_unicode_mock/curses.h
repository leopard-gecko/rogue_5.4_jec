#ifndef MOCK_CURSES_H
#define MOCK_CURSES_H
#include <stdint.h>
#include <wchar.h>
typedef struct { int y,x,rows,cols,by,bx; } WINDOW;
typedef uint64_t chtype;
#define A_CHARTEXT ((chtype)0x1fffff)
#define A_COLOR ((chtype)0xff << 32)
#define PAIR_NUMBER(n) ((int)(((n)&A_COLOR)>>32))
#define A_BOLD ((chtype)1<<21)
#define A_DIM ((chtype)1<<22)
#define A_ITALIC ((chtype)1<<23)
#define A_UNDERLINE ((chtype)1<<24)
#define A_BLINK ((chtype)1<<25)
#define A_REVERSE ((chtype)1<<26)
#define A_STANDOUT ((chtype)1<<27)
extern int LINES,COLS;
#define getmaxyx(w,y,x) ((y)=(w)->rows,(x)=(w)->cols)
#define getbegyx(w,y,x) ((y)=(w)->by,(x)=(w)->bx)
#define getyx(w,yy,xx) ((yy)=(w)->y,(xx)=(w)->x)
chtype mvwinch(WINDOW *,int,int);
int pair_content(short,short *,short *);
int color_content(short,short *,short *,short *);
#define OK 0
#define ERR (-1)
#define KEY_CODE_YES 256
#define KEY_BACKSPACE 257
#define KEY_DC 258
#define KEY_ENTER 259
#define KEY_UP 260
#define KEY_DOWN 261
#define KEY_LEFT 262
#define KEY_RIGHT 263
int wget_wch(WINDOW *, wint_t *);
int waddch(WINDOW *, chtype);
int wmove(WINDOW *, int, int);
#endif
