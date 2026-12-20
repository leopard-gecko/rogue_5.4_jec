#ifndef JEC_WIN_TEXT_H
#define JEC_WIN_TEXT_H
#ifdef _WIN32
/* Include curses.h first. No changes to Unix drawing APIs. */
int jec_win_waddstr(WINDOW *, const char *);
int jec_win_mvwaddstr(WINDOW *, int, int, const char *);
int jec_win_wprintw(WINDOW *, const char *, ...);
int jec_win_mvwprintw(WINDOW *, int, int, const char *, ...);
void jec_win_restore_nonbmp(WINDOW *, void (*)(const char *),
                            const unsigned char *, int);
#endif
#endif
