/* Keep terminfo capability macros separate from Rogue's own identifiers. */
#include <curses.h>
#include <term.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <errno.h>
#include "jec_win_console.h"


/* Visibility is a presentation preference, not game state. A scoped
 * prompt can nest (for example, an options editor waiting for Space).
 * Do not send cursor escapes during a replay or while curses is ended.
 * The Windows adapter also synchronizes the terminal profile shape. */
extern bool Jec_cursor;
extern int rg_playing(void);
static unsigned cursor_prompts;

void
jec_cursor_sync(void)
{
#ifdef _WIN32
    if (stdscr && !rg_playing())
        jec_win_cursor_visible(Jec_cursor || cursor_prompts);
#else
    if (stdscr && !isendwin() && !rg_playing())
        (void)curs_set(Jec_cursor || cursor_prompts ? 1 : 0);
#endif
}

void
jec_cursor_push(void)
{
    ++cursor_prompts;
    jec_cursor_sync();
}

void
jec_cursor_pop(void)
{
    if (cursor_prompts) --cursor_prompts;
    jec_cursor_sync();
}

/* -s runs without initscr. Leave redirected output free of escapes. */
int
jec_listing_colors(void)
{
#ifdef _WIN32
    return jec_win_vt_ready() ? 256 : 0;
#else
    int err;
    if (!isatty(1) || setupterm(NULL, 1, &err) != OK || err != 1)
        return 0;
    return tigetnum("colors");
#endif
}

/* Match the JEC terminal defaults while curses owns a color screen.
 * SGR alone cannot set the color of a terminal's untouched margins.
 * Track the live terminal separately from the user's color preference. */
#define GAME_DEFAULTS "\033]10;#c0c0c0\007\033]11;#000000\007"
#define RESET_DEFAULTS "\033]110\007\033]111\007\033[39;49m"
static volatile sig_atomic_t applied;

#ifdef SIGTSTP
/* ncurses can suspend through its own endwin, bypassing jec_endwin.
 * Keep its job control and use only write for our color sequences. */
static void (*curses_stop)(int);

static void
suspend_screen(int sig)
{
    int saved = errno;
    if (applied)
        (void)write(STDOUT_FILENO, RESET_DEFAULTS, sizeof RESET_DEFAULTS - 1);
    curses_stop(sig);
    if (applied)
        (void)write(STDOUT_FILENO, GAME_DEFAULTS, sizeof GAME_DEFAULTS - 1);
    errno = saved;
}
#endif

void
jec_screen_signals(void)
{
#ifdef _WIN32
    jec_win_console_begin();
#endif
#ifdef SIGTSTP
    struct sigaction action;
    if (sigaction(SIGTSTP, NULL, &action) == 0 &&
        !(action.sa_flags & SA_SIGINFO) && action.sa_handler != SIG_DFL &&
        action.sa_handler != SIG_IGN && action.sa_handler != suspend_screen) {
        curses_stop = action.sa_handler;
        action.sa_handler = suspend_screen;
        (void)sigaction(SIGTSTP, &action, NULL);
    }
#endif
}

#ifndef _WIN32
static void
restore_defaults(void)
{
    if (!applied) return;
    fputs(RESET_DEFAULTS, stdout);
    fflush(stdout);
    applied = 0;
}

#endif
int
jec_terminal_mode(int enabled)
{
#ifdef _WIN32
    /* PDCursesMod owns the screen. No OSC/SGR mixed into its renderer.
       Both enabling and disabling require a fresh blank frame. */
    int changed = applied != !!enabled;
    applied = !!enabled;
    return changed;
#else
    static int registered;
    if (!enabled) {
        restore_defaults();
        return 0;
    }
    if (applied || !isatty(STDOUT_FILENO)) return 0;
    if (!registered) {
        if (atexit(restore_defaults) != 0) return 0;
        registered = 1;
    }
    applied = 1;
    fputs(GAME_DEFAULTS "\033[37m", stdout);
    fputs(COLORS > 17 ? "\033[48;5;16m" : "\033[40m", stdout);
    fflush(stdout);
    return 1;
#endif
}

/* Also used before exec, which does not run atexit handlers. */
int
jec_endwin(void)
{
#ifdef _WIN32
    int rc = stdscr && !isendwin() ? endwin() : OK;
    jec_win_console_end();
    applied = 0;
    return rc;
#else
    int rc = endwin();
    restore_defaults();
    return rc;
#endif
}
