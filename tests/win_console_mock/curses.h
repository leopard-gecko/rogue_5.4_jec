#ifndef MOCK_CURSES_H
#define MOCK_CURSES_H
typedef struct { int keypad, y, x, by, bx, leave, touched, cleared; } WINDOW;
extern WINDOW *stdscr, *curscr;
extern int LINES,COLS;
#define ERR -1
#define getyx(w, yy, xx) ((yy)=(w)->y, (xx)=(w)->x)
#define getbegyx(w, yy, xx) ((yy)=(w)->by, (xx)=(w)->bx)
#define is_leaveok(w) ((w)->leave)
#define is_wintouched(w) ((w)->touched)
#define is_cleared(w) ((w)->cleared)
#define is_linetouched(w,y) ((void)(y),(w)->touched)
#define getmaxyx(w,y,x) ((void)(w),(y)=LINES,(x)=COLS)
int curs_set(int);
int isendwin(void);
int endwin(void);
int wrefresh(WINDOW *);
int napms(int);
void keypad(WINDOW *,int);
int resize_term(int,int);
#endif
