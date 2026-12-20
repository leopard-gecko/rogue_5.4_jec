/*
 * Various input/output functions
 *
 * @(#)io.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#ifndef _WIN32
#include <poll.h>
#endif
#include "rogue.h"
#include "jec_edit_keys.h"

/*
 * msg:
 *	Display a message at the top of the screen.
 */
/* One logical message in either language. The top line, including
 * any More marker, must leave the rightmost cell unused. */
static char Msgbuf[JEC_MSG_BYTES];
static size_t Newpos;
static char Displayed[JEC_MSG_BYTES]; /* actual final page, not Ctrl-P history */
static char live_key(int text);

static void
clear_message_buffer(void)
{
    Newpos = 0;
    Msgbuf[0] = '\0';
}

/* Editors and the restore banner draw directly on the message line.
 * They have already been acknowledged by the player and are not pages
 * that can be reconstructed from the message history. */
void
jec_message_invalidate_page(void)
{
    Displayed[0] = '\0';
}

/* Additional intra-message pages are presentation only. Neither consume
 * replay data nor call look(FALSE), which can use RNG during hallucination.
 * Live waits deliberately use the normal terminal/EOF/signal handling
 * without rg_key(); nested rg_pause() (e.g. save prompts) is untouched. */
static void
page_space(void)
{
    if (!rg_playing()) {
        jec_cursor_push();
        while (live_key(FALSE) != ' ') continue;
        jec_cursor_pop();
    }
}

static int
message_cells(void)
{
    return COLS - 1;
}

static const char *
message_marker(void)
{
    return JSTR("--続く--", "--More--");
}

static int
more_cells(void)
{
    return message_cells() - jrogue_text_width(message_marker());
}

static void
message_cursor(int cells)
{
    move(0, cells < COLS ? cells : COLS - 1);
}

/* Clear before drawing so clrtoeol() cannot erase the dungeon row if
 * a terminal reports a different cursor position after a wide glyph. */
static int
draw_message_part(const char *text, size_t n, int remember)
{
    char part[JEC_MSG_BYTES];
    int cells;
    memcpy(part, text, n);
    part[n] = '\0';
    cells = jrogue_text_width(part);
    move(0, 0);
    clrtoeol();
    addstr(part);
    message_cursor(cells);
    if (remember)
        strcpy(Displayed, part);
    return cells;
}

static void
more_marker(int column)
{
    const char *marker = message_marker();
    mvaddstr(0, column, marker);
    message_cursor(column + jrogue_text_width(marker));
}

/* A logical message boundary has exactly one recorded acknowledgment.
 * If its final page was nearly full, reflow that page only now. The
 * tail is acknowledged with a display-only Space after the recorded
 * acknowledgment; ESC can still cancel at the ordinary boundary.
 * Never use Huh, which may refer to a different logical message. */
int
jec_message_more(int allow_escape)
{
    int column = Mpos, ch;
    size_t split = 0;
    if (Mpos > more_cells()) {
        if (Displayed[0] && jrogue_text_width(Displayed) == Mpos) {
            split = jrogue_text_prefix_cells(Displayed, more_cells());
            column = draw_message_part(Displayed, split, FALSE);
        } else {
            /* A direct editor or restore banner has no pending
             * unacknowledged message text. Do not overwrite its tail
             * or draw a stale message from history. */
            move(0, 0);
            clrtoeol();
            column = 0;
        }
    }
    more_marker(column);
    refresh();
    if (!allow_escape)
        wait_for(' ');
    else {
        while ((ch = readchar()) != ' ')
            if (ch == ESCAPE)
                return ESCAPE;
    }
    if (split) {
        const char *tail = Displayed + split;
        column = draw_message_part(tail, strlen(tail), FALSE);
        more_marker(column);
        refresh();
        page_space();
    }
    return ~ESCAPE;
}

/* Only an intermediate page reserves the marker's columns. Final
 * pages use all 79 safe columns. Split at whole grapheme boundaries. */
static int
show_message_pages(const char *page)
{
    int cells;
    for (;;) {
        size_t len = strlen(page);
        size_t n = jrogue_text_prefix_cells(page, message_cells());
        if (n < len)
            n = jrogue_text_prefix_cells(page, more_cells());
        if (!n && len)
            n = jrogue_text_next(page, 0);
        cells = draw_message_part(page, n, n == len);
        if (n == len) return cells;
        more_marker(cells);
        refresh();
        page_space();
        page += n;
    }
}

/* VARARGS1 */
msg(char *fmt, ...)
{
    va_list ap;

    if (*fmt == '\0')
    {
        move(0, 0);
        clrtoeol();
        Mpos = 0;
        jec_message_invalidate_page();
        return ~ESCAPE;
    }
    va_start(ap, fmt);
    doadd(fmt, ap);
    va_end(ap);
    return endmsg();
}

/* VARARGS1 */
addmsg(char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    doadd(fmt, ap);
    va_end(ap);
}

/* Display a complete logical message, preserving one ordinary More
 * wait between separate messages and none for extra presentation pages. */
endmsg()
{
    char *sp;
    if (Jec_utf8)
        jec_clean_message(Msgbuf);
    else
        for (sp = Msgbuf; *sp != '\0'; ++sp)
            if ((unsigned char)*sp < ' ' || (unsigned char)*sp > '~')
                *sp = '?';

    /* Preserve the original history and capitalization order. */
    if (Save_msg)
        strcpy(Huh, Msgbuf);
    if (Mpos)
    {
        look(FALSE);
        if (jec_message_more(Msg_esc) == ESCAPE)
        {
            clear_message_buffer();
            jec_message_invalidate_page();
            Mpos = 0;
            Msg_esc = FALSE;
            return ESCAPE;
        }
    }
    /* Only ASCII letters may be capitalized bytewise. */
    if (Msgbuf[0] >= 'a' && Msgbuf[0] <= 'z' && !Lower_msg && Msgbuf[1] != ')')
        Msgbuf[0] = Msgbuf[0] - 'a' + 'A';
    Mpos = show_message_pages(Msgbuf);
    clear_message_buffer();
    refresh();
    return ~ESCAPE;
}

/* Append before paging; never discard an entire English fragment
 * merely because the message will exceed a screen row. Keep the
 * existing bounded history size, ending at a whole grapheme. */
doadd(fmt, args)
char *fmt;
va_list args;
{
    char buf[JEC_MSG_BYTES];
    char *full = buf;
    va_list copy;
    int used;
    size_t n;

    va_copy(copy, args);
    used = vsnprintf(buf, sizeof buf, fmt, copy);
    va_end(copy);
    if (used < 0) return;
    if ((size_t)used >= sizeof buf) {
        /* Format the complete fragment to find the true last grapheme
         * fitting the message buffer, even across a byte boundary. */
        full = malloc((size_t)used + 1);
        if (!full) return;
        if (vsnprintf(full, (size_t)used + 1, fmt, args) != used) {
            free(full);
            return;
        }
    }
    n = jrogue_text_prefix(full, sizeof Msgbuf - 1 - Newpos);
    memcpy(Msgbuf + Newpos, full, n);
    Newpos += n;
    Msgbuf[Newpos] = '\0';
    if (full != buf) free(full);
}

/*
 * step_ok:
 *	Returns true if it is ok to step on ch
 */
step_ok(ch)
char ch;
{
    switch (ch)
    {
	case ' ':
	case '|':
	case '-':
	    return FALSE;
	default:
	    return (!isalpha(ch));
    }
}

/*
 * readchar:
 *	Reads and returns a character, checking for gross input errors
 */
static unsigned char label_pending[32];
static int label_pos, label_len;

/* Most callers ask for input at a prompt. The command loop uses the
 * gameplay entry point instead, so waiting at the hero does not show
 * a cursor when nocursor is selected. Replay never displays a prompt. */
static int
read_key(int prompt, int text)
{
    char c;
    if (rg_replay(&c))
        return c;
    if (prompt) jec_cursor_push();
    c = live_key(text);
    if (prompt) jec_cursor_pop();
    rg_key(c);
    return c;
}

readchar()
{
    return read_key(TRUE, FALSE);
}

int
jec_play_key(void)
{
    return read_key(FALSE, FALSE);
}

/* A real terminal byte, with the original resize, EOF and signal handling.
 * This is also used for display-only More waits, without touching rg.c. */
static char
live_key(int text)
{
    register int cnt;
    char c;
    extern int (*tstp_handler)();

#ifdef _WIN32
    int key = text ? jec_win_read_text_byte() : jec_win_read_byte();
    if (key < 0) auto_save(0);
    return (char)key;
#else
    if (label_pos < label_len)
        return label_pending[label_pos++];
    cnt = 0;
#ifdef SIGTSTP
    signal(SIGTSTP, tstp_handler);
#endif
    keep_scr();
    for (errno = 0; read(0, &c, 1) <= 0; errno = 0)
        if (errno == EINTR)
            keep_scr();
        else if (cnt++ > 100)
            auto_save(0);
        else if (errno == EAGAIN)
            fcntl(0, F_SETFL, fcntl(0, F_GETFL, 0) & ~O_NONBLOCK);
    return c;
#endif
}

#ifndef _WIN32
/* Decode the CSI/SS3 sequences sent by ANSI terminals, including
 * application-cursor mode and modifier parameters. Complete unknown
 * navigation/function sequences are ignored. A lone Escape still
 * cancels after the same 100ms lookahead used for Delete in Phase 6c.
 * If the sequence is incomplete, preserve the following bytes.
 */
static int
edit_escape(void)
{
    unsigned char tail[sizeof label_pending];
    int n = 0, complete = 0, key = -2;
    struct pollfd input = { 0, POLLIN, 0 };

    while (n < (int)sizeof tail) {
        unsigned char ch;
        if (poll(&input, 1, 100) <= 0 || read(0, &ch, 1) != 1)
            break;
        tail[n++] = ch;
        if (n == 1) {
            if (ch != '[' && ch != 'O') break;
            continue;
        }
        if (ch >= 0x40 && ch <= 0x7e) {
            complete = 1;
            if (ch == 'D') key = JEC_EDIT_LEFT;
            else if (ch == 'C') key = JEC_EDIT_RIGHT;
            else if (tail[0] == '[' && ch == '~' &&
                     tail[1] == '3' && (n == 3 || tail[2] == ';'))
                key = JEC_EDIT_DELETE;
            break;
        }
        if (ch < 0x20 || ch > 0x3f) break;
    }
    if (complete) return key;
    memcpy(label_pending, tail, n);
    label_pos = 0;
    label_len = n;
    return ESCAPE;
}
#endif

/* Record a normalized editor key, never raw terminal escape sequences.
 * Previous-field is recorded as a decision: the editable filename's
 * initial value can differ when a save is restored on another machine.
 * An ignored key does not advance the replay stream. */
int
jec_label_key(int can_previous)
{
    char recorded;
    int key;
    if (rg_replay(&recorded)) return (unsigned char)recorded;
    jec_cursor_push();
    do {
        key = (unsigned char)live_key(TRUE);
#ifndef _WIN32
        if (key == ESCAPE && label_pos >= label_len)
            key = edit_escape();
        else if (key >= JEC_EDIT_LEFT && key <= JEC_EDIT_INIT_FRUIT_EN)
            key = -2; /* invalid raw UTF-8 bytes, not editor events */
#endif
    } while (key == -2);
    if (key == '-' && can_previous) key = JEC_EDIT_PREVIOUS;
    jec_cursor_pop();
    rg_key((char)key);
    return key;
}

/*
 * status:
 *	Display the important stats line.  Keep the cursor where it was.
 */
status()
{
    register int oy, ox, temp;
    char buf[2*MAXSTR];
    static int hpwidth = 0;
    static int s_hungry, s_language = -1;
    static int s_lvl;
    static int s_pur = -1;
    static int s_maxhp = -1;
    static int s_hp;
    static int s_arm;
    static str_t s_str;
    static long s_exp = 0;
    static char *state_name[] =
    {
	"", "Hungry", "Weak", "Faint"
    };

    /*
     * If nothing has changed since the last status, don't
     * bother.
     */
    temp = (Cur_armor != NULL ? Cur_armor->o_arm : Pstats.s_arm);
    if (s_hp == Pstats.s_hpt && s_exp == Pstats.s_exp && s_pur == Purse
	&& s_arm == temp && s_str == Pstats.s_str && s_lvl == Level
	&& s_hungry == Hungry_state
	&& s_language == Jec_ja && !Stat_msg
	)
	    return;

    s_language = Jec_ja;
    s_arm = temp;

    getyx(stdscr, oy, ox);
    if (s_maxhp != Max_hp)
    {
	temp = Max_hp;
	s_maxhp = Max_hp;
	for (hpwidth = 0; temp; hpwidth++)
	    temp /= 10;
    }

    /*
     * Save current status
     */
    s_lvl = Level;
    s_pur = Purse;
    s_hp = Pstats.s_hpt;
    s_str = Pstats.s_str;
    s_exp = Pstats.s_exp;
    s_hungry = Hungry_state;

    if (Jec_ja)
    {
        static const char *const hunger[] = { "", "空腹", "飢餓", "瀕死" };
        int width = NUMCOLS - 1;
        snprintf(buf, sizeof buf,
            "階: %d  金塊: %-5d  体力: %*d(%*d)  強さ: %2d(%d)  守備: %-2d  経験: %d/%ld  %s",
            Level, Purse, hpwidth, Pstats.s_hpt, hpwidth, Max_hp,
            Pstats.s_str, Max_stats.s_str, 10 - s_arm, Pstats.s_lvl,
            Pstats.s_exp, hunger[Hungry_state]);
        if (jrogue_text_width(buf) > width)
            snprintf(buf, sizeof buf, "階%d 金%d 体力%d/%d 力%d/%d 守%d 経験%d/%ld %s",
                Level, Purse, Pstats.s_hpt, Max_hp, Pstats.s_str,
                Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp,
                hunger[Hungry_state]);
        buf[jrogue_text_prefix_cells(buf, width)] = '\0';
        if (Stat_msg) msg("%s", buf);
        else mvaddstr(STATLINE, 0, buf);
    }
    else if (Stat_msg)
    {
	move(0, 0);
	msg("Level: %d  Gold: %-5d  Hp: %*d(%*d)  Str: %2d(%d)  Arm: %-2d  Exp: %d/%ld  %s",
	    Level, Purse, hpwidth, Pstats.s_hpt, hpwidth, Max_hp, Pstats.s_str,
	    Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp,
	    state_name[Hungry_state]);
    }
    else
    {
	move(STATLINE, 0);
	snprintf(buf, sizeof buf, "Level: %d  Gold: %-5d  Hp: %*d(%*d)  Str: %2d(%d)  Arm: %-2d  Exp: %d/%ld  %s",
	    Level, Purse, hpwidth, Pstats.s_hpt, hpwidth, Max_hp, Pstats.s_str,
	    Max_stats.s_str, 10 - s_arm, Pstats.s_lvl, Pstats.s_exp,
	    state_name[Hungry_state]);
	printw("%.*s", COLS, buf);
    }

    clrtoeol();
    move(oy, ox);
}

/*
 * wait_for
 *	Sit around until the guy types the right key
 */
wait_for(ch)
register char ch;
{
    register int c;

    jec_cursor_push();
    if (ch == '\n')
	while ((c = readchar()) != '\n' && c != '\r')
	    continue;
    else
	while (readchar() != ch)
	    continue;
    jec_cursor_pop();
}

#ifdef _WIN32
/* As in 5.3 JEC, restore the dungeon via curses. Do not let an
 * inventory/help/options window (or its leaveok flag) become the input
 * target of the next command. Replay never publishes these extra frames. */
void
jec_win_return_from_overlay(void)
{
    if (!stdscr || isendwin() || rg_playing())
        return;
    leaveok(stdscr, FALSE);
    wmove(stdscr, Hero.y, Hero.x);
    clearok(stdscr, TRUE);
    touchwin(stdscr);
    wrefresh(stdscr);
}
#endif

/*
 * show_win:
 *	Function used to display a window and wait before returning
 */
show_win(message)
char *message;
{
    register WINDOW *win;

    win = Hw;
    wmove(win, 0, 0);
    waddstr(win, message);
    touchwin(win);
    wmove(win, Hero.y, Hero.x);
    wrefresh(win);
    wait_for(' ');
#ifdef _WIN32
    jec_win_return_from_overlay();
#else
    clearok(curscr, TRUE);
    touchwin(stdscr);
#endif
}

/*
 * keep_scr:
 *	A curses that goes by the window is left with a screen of the
 *	wrong size when the window changes, and makes it over, empty,
 *	when the game comes back from a shell or from being stopped.
 *	Keep the library's screen the size of the window, but no
 *	smaller than the game's, keep a copy of what is on it, and put
 *	that back whenever the screen has been made over.  A window
 *	put in stdscr's place for a while is left alone.  ncurses
 *	keeps what is on its screen when it changes its size, and
 *	there this does nothing.  LINES and COLS are the library's
 *	own from here on.
 */
#undef LINES
#undef COLS

keep_scr()
{
    static int ky, kx;
    static WINDOW *kscr;
    register int y, x;

#if defined(NCURSES_VERSION) || defined(_WIN32)
    return;
#endif
    if (Kw == NULL)
    {
	Kw = newwin(rg_lines, rg_cols, 0, 0);
	kscr = stdscr;
	getmaxyx(stdscr, ky, kx);
    }
    if (stdscr != kscr)
	return;
    if (LINES < rg_lines)
	LINES = rg_lines;
    if (COLS < rg_cols)
	COLS = rg_cols;
    getmaxyx(curscr, y, x);
    if (y != LINES || x != COLS)
    {
	wresize(curscr, LINES, COLS);
	wresize(stdscr, LINES, COLS);
	ky = 0;
    }
    getmaxyx(stdscr, y, x);
    if (y == ky && x == kx)
	overwrite(stdscr, Kw);
    else
    {
	overwrite(Kw, stdscr);
	clearok(curscr, TRUE);
	refresh();
	ky = y;
	kx = x;
    }
}
