/*
 * Defines for things used in mach_dep.c
 *
 * @(#)extern.h X.XX (Berkeley) XX/XX/XX
 */

/*
 * Don't change the constants, since they are used for sizes in many
 * places in the program.
 */

#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>
#include <unistd.h>
#include "jec_windows.h"
#ifdef _WIN32
/* PDCursesMod's narrow string path decodes to a 16-bit wchar_t.
   Use scalar-aware string output throughout Windows game drawing. */
#include "jec_win_text.h"
#define waddstr jec_win_waddstr
#define mvwaddstr jec_win_mvwaddstr
#define addstr(s) jec_win_waddstr(stdscr, (s))
#define mvaddstr(y,x,s) jec_win_mvwaddstr(stdscr, (y), (x), (s))
#define wprintw jec_win_wprintw
#define mvwprintw jec_win_mvwprintw
#define printw(...) jec_win_wprintw(stdscr, __VA_ARGS__)
#define mvprintw(y,x,...) jec_win_mvwprintw(stdscr, (y), (x), __VA_ARGS__)
#endif
#undef LINES
#undef COLS

#define MAXSTR		80	/* maximum length of strings */
#define MAXLINES	32	/* maximum number of screen lines used */
#define MAXCOLS		80	/* maximum number of screen columns used */
#define LINES		rg_lines	/* the size of the screen, as */
#define COLS		rg_cols		/* the game was started with */

extern int rg_lines, rg_cols;

#define RN		(((Seed = Seed*11109+13849) >> 16) & 0xffff)
#ifdef CTRL
#undef CTRL
#endif
#define CTRL(c)		(c & 037)

/*
 * While a saved game is played back, nothing is drawn: see rg.c
 */
#undef refresh
#define refresh()	rg_wrefresh(stdscr)
#undef wrefresh
#define wrefresh(win)	rg_wrefresh(win)
#undef erasechar
#define erasechar()	rg_erasechar()
#undef killchar
#define killchar()	rg_killchar()
#undef CHECKTIME		/* the load check breaks saved games */

#undef unctrl

/*
 * Now all the global variables
 */

extern bool	Got_ltc, In_shell, Wizard;

extern char	Fruit[], Orig_dsusp, Prbuf[], Whoami[];

extern int	Fd;

#ifdef TIOCGLTC
extern struct ltchars	Ltc;
#endif

/*
 * Function types
 */

char	*charge_str(), *choose_str(), *ctime(), *getenv(),
	*inv_name(), *killname(), *nothing(), *nullstr(),
	*num(), *pick_color(), *ring_num(), *set_mname(),
	*type_name(), *vowelstr();

int	msg(char *fmt, ...), addmsg(char *fmt, ...);

int	auto_save(), come_down(), doctor(), endit(), land(), leave(),
	nohaste(), quit(), rollwand(), runners(), sight(), stomach(),
	swander(), tstp(), turn_see(), unconfuse(), unsee(), visuals();

#ifdef CHECKTIME
int	checkout();
#endif
