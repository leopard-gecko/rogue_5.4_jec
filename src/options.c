/*
 * This file has all the code for the option command.  I would rather
 * this command were not necessary, but it is the only way to keep the
 * wolves off of my back.
 *
 * @(#)options.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include <strings.h>
#include "rogue.h"
#include "jec_edit_keys.h"

#define	EQSTR(a, b, c)	(strncmp(a, b, c) == 0)

#define OPT_REDRAW 3
#define	NUM_OPTS	(sizeof optlist / sizeof (OPTION))

/*
 * description of an option and what to do with it
 */
struct optstruct {
    char	*o_name;	/* option name */
    char	*o_prompt;	/* English prompt */
    char	*o_prompt_ja;	/* Japanese prompt */
    int		*o_opt;		/* pointer to thing to set */
		/* function to print value */
    int		(*o_putfunc)();
		/* function to get value interactively */
    int		(*o_getfunc)();
};

typedef struct optstruct	OPTION;

int	put_bool(), get_bool(), put_str(), get_str(), put_inv_t(),
	get_inv_t(), get_sf();

static int put_lang(int *), get_lang(int *, WINDOW *);

OPTION optlist[] = {
    {"terse", "Terse output", "簡潔な表示",
        (int *) &Terse, put_bool, get_bool},
    {"flush", "Flush typeahead during battle", "戦闘時に先行入力をキャンセル",
        (int *) &Fight_flush, put_bool, get_bool},
    {"jump", "Show position only at end of run", "移動中の表示を行わない",
        (int *) &Jump, put_bool, get_bool},
    {"seefloor", "Show the lamp-illuminated floor", "ランプで照らされた床を表示",
        (int *) &See_floor, put_bool, get_sf},
    {"passgo", "Follow turnings in passageways", "通路の角で止まらずに進む",
        (int *) &Passgo, put_bool, get_bool},
    {"score", "Print out tombstone and score when killed", "死亡時に墓標とスコアを表示",
        (int *) &Tombstone, put_bool, get_bool},
    {"inven", "Inventory style", "持ちものの表示方式",
        (int *) &Inv_type, put_inv_t, get_inv_t},
    {"name", "Name", "プレイヤー名",
        (int *) Whoami, put_str, get_str},
    {"fruit", "Fruit", "好きな果物",
        (int *) Fruit, put_str, get_str},
    {"color", "Use color mode", "カラーで表示",
        (int *) &Jec_color, put_bool, get_bool},
    {"cursor", "Show cursor during play", "プレイ中のカーソルを表示",
        (int *) &Jec_cursor, put_bool, get_bool},
    {"language", "Language", "表示する言語",
        &Jec_ja, put_lang, get_lang},
    {"file", "Save file", "セーブファイル名",
        (int *) File_name, put_str, get_str}
};

/*
 * option:
 *	Print and then set options from the terminal
 */
static void
draw_options(void)
{
    register OPTION *op;

    wclear(Hw);
    /*
     * Display current values of options
     */
    for (op = optlist; op < &optlist[NUM_OPTS]; op++)
    {
	pr_optname(op);
	(*op->o_putfunc)(op->o_opt);
	waddch(Hw, '\n');
    }
}

/* Draw only complete characters; keep a long path in its buffer, not
 * on the next option row. For interactive editing show the tail. */
static void
put_value(WINDOW *win, const char *value, int tail)
{
    char shown[2*MAXSTR];
    int y, x, room;
    size_t start = 0;
    getyx(win, y, x);
    room = COLS - 1 - x;
    if (room <= 0) return;
    snprintf(shown, sizeof shown, "%s", value);
    jec_clean_message(shown);
    if (!Jec_utf8) {
        unsigned char *p;
        for (p = (unsigned char *)shown; *p; ++p)
            if (*p >= 128) *p = '?';
    }
    if (tail) {
        while (shown[start] && jrogue_text_width(shown+start) > room)
            start = jrogue_text_next(shown, start);
        waddstr(win, shown+start);
    } else {
        char clipped[2*MAXSTR] = "";
        jrogue_text_append_labeled(clipped, sizeof clipped, room, "", shown, "");
        waddstr(win, clipped);
    }
}

static char *
inventory_style(int value)
{
    static char *ja[] = {"上書き(O)", "低速(S)", "クリア(C)"};
    return JSTR(ja[value], Inv_t_name[value]);
}

static void
space_prompt(void)
{
    wmove(Hw, LINES - 1, 0);
    wclrtoeol(Hw);
    waddstr(Hw, JSTR("--スペースを押してください--", "--Press space to continue--"));
}

option()
{
    OPTION *op;
    int retval = NORM;

    jec_cursor_push();
    draw_options();
    for (op = optlist; op < &optlist[NUM_OPTS]; )
    {
        wmove(Hw, op - optlist, 0);
        pr_optname(op);
        retval = (*op->o_getfunc)(op->o_opt, Hw);
        if (retval == QUIT)
            break;
        if (retval == MINUS) {
            draw_options(); /* clear the previous row's temporary hint */
            if (op > optlist) --op;
            else putchar('\007');
        } else {
            if (retval == OPT_REDRAW) draw_options();
            ++op;
        }
    }
    space_prompt();
    wrefresh(Hw);
    wait_for(' ');
    jec_cursor_pop();
    jec_recolor();
#ifdef _WIN32
    jec_win_return_from_overlay();
#else
    clearok(curscr, TRUE);
    touchwin(stdscr);
#endif
    After = FALSE;
}

/*
 * pr_optname:
 *     Print out the option name prompt
 */
pr_optname(op)
register OPTION *op;
{
    wprintw(Hw, "%s (\"%s\"): ", JSTR(op->o_prompt_ja, op->o_prompt), op->o_name);
}

static char *
language_value(int jp)
{
    return jp ? JSTR("日本語(J)", "Japanese(J)") :
                JSTR("英語(E)", "English(E)");
}

static int
put_lang(int *jp)
{
    return waddstr(Hw, language_value(*jp));
}

/* Language is a normal option row. The key hint appears only after
 * invalid input. Playback consumes the same keys but retains the
 * startup language, just as it does for the cursor preference. */
static int
get_lang(int *jp, WINDOW *win)
{
    int y, x, key, next, old = *jp;
    getyx(win, y, x);
    waddstr(win, language_value(*jp));
    for (;;) {
        wmove(win, y, x);
        wrefresh(win);
        key = readchar();
        if (key == ESCAPE || key == '-') {
            wmove(win, y, x);
            wclrtoeol(win);
            waddstr(win, language_value(*jp));
            return key == ESCAPE ? QUIT : MINUS;
        }
        if (key == '\r' || key == '\n') break;
        if (key == 'j' || key == 'J' || key == 'e' || key == 'E') {
            next = key == 'j' || key == 'J';
            if (rg_playing()) break;
            if (!next || Jec_utf8) {
                *jp = next;
                break;
            }
            /* A narrow build cannot switch to Japanese. Still consume
             * J as a completed selection, just like a wide build. */
            wmove(win, y, x);
            wclrtoeol(win);
            waddstr(win, language_value(*jp));
            wmove(win, y, x + 15);
            put_value(win, "[UTF-8 unavailable]", FALSE);
            return NORM;
        } else {
            wmove(win, y, x + 15);
            wclrtoeol(win);
            put_value(win, JSTR("［日本語(J)、英語(E)］", "(J or E)"), FALSE);
        }
    }
    if (*jp != old) return OPT_REDRAW;
    wmove(win, y, x);
    wclrtoeol(win);
    waddstr(win, language_value(*jp));
    return NORM;
}

/*
 * put_bool
 *	Put out a boolean
 */
put_bool(b)
bool	*b;
{
    waddstr(Hw, *b ? JSTR("有効(T)", "True") : JSTR("無効(F)", "False"));
}

/*
 * put_str:
 *	Put out a string
 */
put_str(str)
char *str;
{
    put_value(Hw, str == Fruit ? jec_fruit() : str, FALSE);
}

/*
 * put_inv_t:
 *	Put out an inventory type
 */
put_inv_t(ip)
int *ip;
{
    waddstr(Hw, inventory_style(*(int *)ip));
}

/*
 * get_bool:
 *	Allow changing a boolean option and print it out
 */
int
get_bool(bp, win)
bool *bp;
WINDOW *win;
{
    register int oy, ox;
    bool op_bad;

    op_bad = TRUE;
    getyx(win, oy, ox);
    waddstr(win, *bp ? JSTR("有効(T)", "True") : JSTR("無効(F)", "False"));
    while (op_bad)
    {
	wmove(win, oy, ox);
	wrefresh(win);
	switch (readchar())
	{
            case 't':
	    case 'T':
		if (bp != &Jec_cursor || !rg_playing()) *bp = TRUE;
		op_bad = FALSE;
		break;
	    case 'f':
	    case 'F':
		if (bp != &Jec_cursor || !rg_playing()) *bp = FALSE;
		op_bad = FALSE;
		break;
	    case '\n':
	    case '\r':
		op_bad = FALSE;
		break;
	    case ESCAPE:
		return QUIT;
	    case '-':
		return MINUS;
	    default:
		wmove(win, oy, ox + 10);
		put_value(win, JSTR("［有効(T)、無効(F)］", "(T or F)"), FALSE);
	}
    }
    wmove(win, oy, ox);
    wclrtoeol(win);
    waddstr(win, *bp ? JSTR("有効(T)", "True") : JSTR("無効(F)", "False"));
    waddch(win, '\n');
    return NORM;
}

/*
 * get_sf:
 *	Change value and handle transition problems from See_floor to
 *	!See_floor.
 */
int
get_sf(bp, win)
int *bp;
WINDOW *win;
{
    bool was_sf;
    int retval;

    was_sf = See_floor;
    retval = get_bool((bool *) bp, win);
    if (was_sf != See_floor)
    {
	if (!See_floor) {
	    See_floor = TRUE;
	    erase_lamp(&Hero, Proom);
	    See_floor = FALSE;
	}
	else
	    look(FALSE);
    }
    return retval;
}

/*
 * get_str:
 *	Set a string option
 */
#define MAXINP	JEC_NAME_BYTES	/* max string to read from terminal or environment */

/* A single editor for names, call/guess labels and paths. Byte offsets
 * always refer to whole graphemes; input length limits are unchanged.
 * Keep the visible slice separate from the stored bytes, including
 * on narrow curses builds. */
struct edit_buffer {
    char text[MAXSTR];
    size_t len, pos, view, max;
    int strict, overflow, bad, have, need, touched;
    char part[5];
};

static void
editor_draw(WINDOW *win, int y, int x, struct edit_buffer *e)
{
    int room = COLS - 1 - x, cell, marker;
    size_t count, i;
    char visible[MAXSTR];
    if (room <= 0) return;
    /* An insertion/deletion can merge adjacent graphemes. */
    e->view = jrogue_text_prefix(e->text, e->view);
    if (e->view > e->pos) e->view = e->pos;
    while (e->view < e->pos &&
           jrogue_text_width_n(e->text, e->pos) -
           jrogue_text_width_n(e->text, e->view) +
           (e->view && room > 1 ? 1 : 0) >= room)
        e->view = jrogue_text_next(e->text, e->view);
    marker = e->view && room > 1;
    cell = jrogue_text_width_n(e->text, e->pos) -
           jrogue_text_width_n(e->text, e->view) + marker;
    count = jrogue_text_prefix_cells(e->text + e->view, room - marker);
    memcpy(visible, e->text + e->view, count);
    visible[count] = 0;
    wmove(win, y, x);
    wclrtoeol(win);
    if (marker) waddch(win, '<');
    if (Jec_utf8) waddstr(win, visible);
    else {
        /* Substitute the same number of display cells for non-ASCII
           graphemes rather than letting cursor position follow bytes. */
        for (i = 0; i < count; ) {
            size_t next = jrogue_text_next(visible, i), j;
            int width = jrogue_text_width_n(visible, next) -
                jrogue_text_width_n(visible, i), ascii = 1;
            for (j = i; j < next; ++j)
                if ((unsigned char)visible[j] >= 128) ascii = 0;
            if (ascii)
                for (j = i; j < next; ++j) waddch(win, visible[j]);
            else
                while (width-- > 0) waddch(win, '?');
            i = next;
        }
    }
    if (cell >= room) cell = room - 1;
    wmove(win, y, x + cell);
    wrefresh(win);
}

static void
editor_erase(struct edit_buffer *e, size_t from, size_t to)
{
    memmove(e->text + from, e->text + to, e->len - to + 1);
    e->len -= to - from;
    e->pos = jrogue_text_prefix(e->text, from);
}

/* Process one normalized key. A rejected path character must not
 * silently shorten a filename; retain the existing overflow policy
 * (Backspace can undo rejected input; Ctrl-U resets the error). */
static void
editor_step(struct edit_buffer *e, int c)
{
    char clean[5];
    size_t start, end;
    e->touched = 1;
    if (c == JEC_EDIT_LEFT) {
        e->pos = jrogue_text_prev(e->text, e->pos);
    } else if (c == JEC_EDIT_RIGHT) {
        e->pos = jrogue_text_next(e->text, e->pos);
    } else if (c == JEC_EDIT_DELETE) {
        end = jrogue_text_next(e->text, e->pos);
        if (end > e->pos) editor_erase(e, e->pos, end);
    } else if (c == (unsigned char)erasechar() || c == '\b' || c == 0177) {
        if (e->overflow) --e->overflow;
        else if (e->pos) {
            start = jrogue_text_prev(e->text, e->pos);
            editor_erase(e, start, e->pos);
        }
    } else if (c == (unsigned char)killchar() || c == CTRL('U')) {
        e->len = e->pos = e->view = 0;
        e->text[0] = 0;
        e->have = e->overflow = e->bad = 0;
    } else {
        if (!e->have) {
            if (c < 32 || (c >= 127 && c < 194) || c > 244) {
                if (e->strict) e->bad = 1;
                return;
            }
            e->need = c < 128 ? 1 : c < 224 ? 2 : c < 240 ? 3 : 4;
        }
        e->part[e->have++] = (char)c;
        if (e->have < e->need) return;
        e->have = 0;
        e->part[e->need] = 0;
        strcpy(clean, e->part);
        jec_clean_message(clean);
        if (strcmp(clean, e->part)) {
            if (e->strict) e->bad = 1;
            return;
        }
        if (e->overflow || e->len + e->need > e->max) {
            if (e->strict) {
                if (e->overflow < 32767) ++e->overflow;
                if (!rg_playing()) beep();
            }
            return;
        }
        memmove(e->text + e->pos + e->need, e->text + e->pos,
                e->len - e->pos + 1);
        memcpy(e->text + e->pos, e->part, e->need);
        e->len += e->need;
        e->pos = jrogue_text_next(e->text, e->pos + e->need - 1);
    }
}

/* The current option value starts at the end, as in 5.4.5.
 * Call names and the S filename prompt start blank as before.
 * The localized default fruit uses a recorded initial language
 * marker so cross-language playback edits the same initial text. */
static int
editor_read(struct edit_buffer *e, WINDOW *win, int y, int x,
            const char *initial, size_t max, int strict, int menu)
{
    int c;
    memset(e, 0, sizeof *e);
    e->max = max;
    e->strict = strict;
    e->len = jrogue_text_prefix(initial, max);
    memcpy(e->text, initial, e->len);
    e->text[e->len] = 0;
    e->pos = e->len;
    editor_draw(win, y, x, e);
    for (;;) {
        c = jec_label_key(menu && (!e->touched || !e->len) && !e->overflow);
        if (e->have && (c & 0xc0) != 0x80) {
            e->have = 0;
            if (strict) e->bad = 1;
        }
        if (c == '\r' || c == '\n') return NORM;
        if (c == ESCAPE) return QUIT;
        if (c == JEC_EDIT_PREVIOUS) return MINUS;
        editor_step(e, c);
        if (!e->have) editor_draw(win, y, x, e);
    }
}

static int
edit_name(char *opt, WINDOW *win)
{
    struct edit_buffer e;
    int y, x, result;
    const char *initial = opt;
    if (opt == Fruit && !strcmp(Fruit, "slime-mold")) {
        char marker;
        if (!rg_replay(&marker)) {
            marker = (char)(Jec_ja ? JEC_EDIT_INIT_FRUIT_JA : JEC_EDIT_INIT_FRUIT_EN);
            rg_key(marker);
        }
        if ((unsigned char)marker == JEC_EDIT_INIT_FRUIT_JA)
            initial = "ネバネバかび";
        else if ((unsigned char)marker == JEC_EDIT_INIT_FRUIT_EN)
            initial = "slime-mold";
        else
            rg_refuse(JSTR("セーブファイルが破損しています。", "Sorry, saved game is damaged."));
    }
    getyx(win, y, x);
    result = editor_read(&e, win, y, x, initial, MAXINP, FALSE, TRUE);
    /* Retain the nonempty-value rule; ESC cancels the current edit.
       An untouched localized default still follows the game language. */
    if (result == NORM && e.len && strcmp(initial, e.text)) strcpy(opt, e.text);
    wmove(win, y, x);
    wclrtoeol(win);
    put_value(win, opt == Fruit ? jec_fruit() : opt, FALSE);
    waddch(win, '\n');
    wrefresh(win);
    return result;
}

int
jec_get_label(char *opt, WINDOW *win)
{
    struct edit_buffer e;
    int y, x, result;
    jec_cursor_push();
    getyx(win, y, x);
    if (win == stdscr) jec_message_invalidate_page();
    result = editor_read(&e, win, y, x, "", MAXINP, FALSE, FALSE);
    if (result == NORM && e.len) strcpy(opt, e.text);
    wmove(win, y, x);
    wclrtoeol(win);
    if (result == NORM) put_value(win, opt, TRUE);
    wrefresh(win);
    Mpos = x + jrogue_text_width(e.text);
    if (Mpos >= COLS) Mpos = COLS - 1;
    jec_cursor_pop();
    return result;
}

/* dest may alias src. An empty option keeps the original "ask at S"
 * behavior. A non-empty path is validated before changing dest. */
int
jec_save_path(char *dest, const char *src, size_t len)
{
    char raw[MAXSTR], checked[MAXSTR], expanded[MAXSTR];
    const char *rest;
    size_t home;
    if (len >= MAXSTR || memchr(src, 0, len)) return FALSE;
    memcpy(raw, src, len);
    raw[len] = 0;
    if (raw[0] == '~') {
        rest = raw + 1;
#ifdef _WIN32
        while (*rest == '/' || *rest == '\\') ++rest;
#else
        while (*rest == '/') ++rest;
#endif
        home = strlen(Home);
        if (!home || home + strlen(rest) >= MAXSTR) return FALSE;
        snprintf(expanded, sizeof expanded, "%s%s", Home, rest);
        strcpy(raw, expanded);
    }
    strcpy(checked, raw);
    jec_clean_message(checked);
    if (strcmp(raw, checked)) return FALSE;
    strcpy(dest, raw);
    return TRUE;
}

/* The filename field is distinct from wizard numeric input. Consume
 * exactly the old Return, minus and Escape keys in options. Escape cancels the current edit (and S cancels the save). */
int
jec_get_filename(char *opt, WINDOW *win)
{
    struct edit_buffer e;
    char path[MAXSTR];
    int y, x, result, menu = win != stdscr;

    jec_cursor_push();
    getyx(win, y, x);
    if (!menu) jec_message_invalidate_page();
    if (menu) {
        wmove(win, LINES - 2, 0);
        wclrtoeol(win);
        wmove(win, y, x);
    }
    result = editor_read(&e, win, y, x, menu ? opt : "",
                         MAXSTR - 1, TRUE, menu);
    if (result == NORM && (e.len || e.overflow || e.bad)) {
        if (e.bad || e.have || e.overflow || !jec_save_path(path, e.text, e.len)) {
            if (!menu) {
                jec_cursor_pop();
                return MINUS; /* S will ask for another name */
            }
            if (!rg_playing()) {
                beep();
                wmove(win, LINES - 2, 0);
                wclrtoeol(win);
                put_value(win, JSTR("不正なファイル名、または79バイト超過です。",
                    "Invalid filename or path exceeds 79 bytes."), FALSE);
            }
        } else {
            strcpy(opt, path);
        }
    }
    wmove(win, y, x);
    wclrtoeol(win);
    put_value(win, opt, FALSE);
    if (menu) waddch(win, '\n');
    wrefresh(win);
    if (!menu) Mpos = x + jrogue_text_width(opt);
    if (Mpos >= COLS) Mpos = COLS-1;
    jec_cursor_pop();
    return result;
}

int
get_str(opt, win)
register char *opt;
WINDOW *win;
{
    register char *sp;
    register int c, oy, ox;
    register int i;
    static char buf[MAXSTR];

    if (opt == Whoami || opt == Fruit)
        return edit_name(opt, win);
    if (opt == File_name)
        return jec_get_filename(opt, win);

    getyx(win, oy, ox);
    if (win == stdscr) jec_message_invalidate_page();
    wrefresh(win);
    /*
     * loop reading in the string, and put it in a temporary buffer
     */
    for (sp = buf; (c = readchar()) != '\n' && c != '\r' && c != ESCAPE;
	wclrtoeol(win), wrefresh(win))
    {
	if (c == -1)
	    continue;
	else if (c == erasechar() || c == '\b' || c == 0177)	/* erase */
	{
	    if (sp > buf)
	    {
		sp--;
		for (i = strlen(unctrl(*sp)); i; i--)
		    waddch(win, '\b');
	    }
	    continue;
	}
	else if (c == killchar() || c == CTRL('U'))	/* kill the line */
	{
	    sp = buf;
	    wmove(win, oy, ox);
	    continue;
	}
	else if (sp == buf)
	{
	    if (c == '-' && win != stdscr)
		break;
	}
	if (sp >= &buf[MAXINP] || !(isprint((unsigned char) c) || c == ' '))
	    putchar(CTRL('G'));
	else
	{
	    *sp++ = c;
	    waddstr(win, unctrl(c));
	}
    }
    *sp = '\0';
    if (sp > buf) /* only change option if something has been typed */
        strucpy(opt, buf, strlen(buf));
    mvwprintw(win, oy, ox, "%s\n", opt);
    wrefresh(win);
    if (win == stdscr)
	Mpos += sp - buf;
    if (c == '-')
	return MINUS;
    else if (c == ESCAPE)
	return QUIT;
    else
	return NORM;
}

/*
 * get_inv_t
 *	Get an inventory type name
 */
int
get_inv_t(ip, win)
int *ip;
WINDOW *win;
{
    register int oy, ox;
    bool op_bad;

    op_bad = TRUE;
    getyx(win, oy, ox);
    waddstr(win, inventory_style(*ip));
    while (op_bad)
    {
	wmove(win, oy, ox);
	wrefresh(win);
	switch (readchar())
	{
	    case 'o':
	    case 'O':
		*ip = INV_OVER;
		op_bad = FALSE;
		break;
	    case 's':
	    case 'S':
		*ip = INV_SLOW;
		op_bad = FALSE;
		break;
	    case 'c':
	    case 'C':
		*ip = INV_CLEAR;
		op_bad = FALSE;
		break;
	    case '\n':
	    case '\r':
		op_bad = FALSE;
		break;
	    case ESCAPE:
		return QUIT;
	    case '-':
		return MINUS;
	    default:
		wmove(win, oy, ox + 15);
		put_value(win, JSTR("［上書き(O)、低速(S)、クリア(C)］", "(O, S, or C)"), FALSE);
	}
    }
    wmove(win, oy, ox);
    wclrtoeol(win);
    wprintw(win, "%s\n", inventory_style(*ip));
    return NORM;
}

#ifdef MASTER
/*
 * get_num:
 *	Get a numeric option
 */
get_num(opt, win)
short *opt;
WINDOW *win;
{
    register int i;
    char buf[MAXSTR];

    buf[0] = '\0';
    if ((i = get_str(buf, win)) == NORM)
	*opt = atoi(buf);
    return i;
}
#endif

/*
 * parse_opts:
 *	Parse options from string, usually taken from the environment.
 *	The string is a series of comma seperated values, with booleans
 *	being stated as "name" (true) or "noname" (false), and strings
 *	being "name=....", with the string being defined up to a comma
 *	or the end of the entire option string.
 */
parse_opts(str)
register char *str;
{
    register char *sp;
    register OPTION *op;
    register int len;
    register char **i;
    register char *start;

    while (*str)
    {
	/*
	 * Get option name
	 */
	for (sp = str; isalpha((unsigned char) *sp); sp++)
	    continue;
	len = sp - str;
        /* Already handled before curses initialization. Never reinterpret
         * a language value as a separate gameplay option. */
        if (len == 8 && !strncasecmp(str, "language", 8) && *sp == '=') {
            sp += strcspn(sp, ",");
            while (*sp && !isalpha((unsigned char)*sp)) sp++;
            str = sp;
            continue;
        }
	/*
	 * Look it up and deal with it
	 */
	for (op = optlist; op < &optlist[NUM_OPTS]; op++)
	    if (EQSTR(str, op->o_name, len))
	    {
                if (op->o_putfunc == put_lang) {
                    /* jec_init_language handles the exact startup token.
                     * Never treat its integer as a writable string. */
                    sp += strcspn(sp, ",");
                    break;
                }
		if (op->o_putfunc == put_bool)	/* if option is a boolean */
		    *(bool *)op->o_opt = TRUE;	/* NOSTRICT */
		else				/* string option */
		{
		    /*
		     * Skip to start of string value
		     */
		    for (str = *sp ? sp + 1 : sp; *str == '='; str++)
			continue;
		    start = (char *) op->o_opt;		/* NOSTRICT */
		    /*
		     * Skip to end of string value
		     */
		    for (sp = str; *sp && *sp != ','; sp++)
			continue;
		    /*
		     * check for type of inventory
		     */
		    if (op->o_putfunc == put_inv_t)
		    {
			/* Inventory option tokens are ASCII, not UTF-8 bytes. */
			if (*str >= 'a' && *str <= 'z')
			    *str = *str - 'a' + 'A';
			for (i = Inv_t_name; i <= &Inv_t_name[INV_CLEAR]; i++)
			    if (strncmp(str, *i, sp - str) == 0)
			    {
				Inv_type = i - Inv_t_name;
				break;
			    }
		    }
		    else
		    {
                        if (start == File_name) {
                            if (!jec_save_path(start, str, sp-str)) {
                                fprintf(stderr, "%s\n", JSTR(
                                    "セーブファイル名が不正か、79バイトを超えています。",
                                    "Invalid save filename or path exceeds 79 bytes."));
                                jec_error_exit(1);
                            }
                        } else
                            strucpy(start, str, sp - str);
		    }
		}
		break;
	    }
	    /*
	     * check for "noname" for booleans
	     */
	    else if (op->o_putfunc == put_bool
	      && EQSTR(str, "no", 2) && EQSTR(str + 2, op->o_name, len - 2))
	    {
		*(bool *)op->o_opt = FALSE;	/* NOSTRICT */
		break;
	    }

	/*
	 * skip to start of next option name
	 */
	while (*sp && !isalpha((unsigned char) *sp))
	    sp++;
	str = sp;
    }
}

/*
 * strucpy:
 *	Copy string using unctrl for things
 */
strucpy(s1, s2, len)
register char *s1;
register char *s2;
register int len;
{
    if (s1 == Whoami || s1 == Fruit) {
        char tmp[MAXINP+1];
        int size = len > MAXINP ? MAXINP : len;
        if (len > size)
            while (size && ((unsigned char)s2[size] & 0xc0) == 0x80) --size;
        memcpy(tmp, s2, size);
        tmp[size] = 0;
        jec_clean_message(tmp);
        strcpy(s1, tmp);
        return;
    }
    if (len > MAXINP)
	len = MAXINP;
    while (len--)
    {
	if (isprint((unsigned char) *s2) || *s2 == ' ')
	    *s1++ = *s2;
	s2++;
    }
    *s1 = '\0';
}
