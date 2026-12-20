/* Exercise the actual score and standout adapters with a real curses library. */
#include <curses.h>
#include "../src/rogue.h"
#undef wrefresh

WINDOW *Hw;
int rg_lines = 24, rg_cols = 80;
int jec_terminal_mode(int enabled) { (void)enabled; return 0; }
#ifdef _WIN32
int jec_win_refresh(WINDOW *win, int remember)
{
    (void)remember;
    return wrefresh(win);
}

#endif

static void
check(int ok, const char *what)
{
    if (!ok) {
        endwin();
        fprintf(stderr, "FAIL: %s\n", what);
        exit(1);
    }
}

static chtype
row(enum jec_score_part part, int y)
{
    jec_score_style(part);
    check(mvaddstr(y, 0, "1 Score") != ERR, "write score");
    return mvwinch(stdscr, y, 0);
}

static void
pair(chtype c, short *fg, short *bg)
{
    check(pair_content(PAIR_NUMBER(c), fg, bg) == OK, "read pair");
}

static int
highlighted(chtype c)
{
#ifdef _WIN32
    return (c & A_REVERSE) != 0 &&
        !(c & (A_STANDOUT & ~A_REVERSE));
#else
    return (c & A_STANDOUT) != 0;
#endif
}

static void
colors(void)
{
    chtype title, columns, body, record, after;
    short tf, tb, bf, bb;
    title = row(JEC_TITLE, 0);
    columns = row(JEC_COLUMNS, 1);
    body = row(JEC_ROW, 2);
    record = row(JEC_CURRENT, 3);
    jec_score_style(JEC_NORMAL);
    after = row(JEC_ROW, 4);
    pair(title, &tf, &tb);
    pair(body, &bf, &bb);
    check(PAIR_NUMBER(columns) == PAIR_NUMBER(title), "same headings");
    check(PAIR_NUMBER(after) == PAIR_NUMBER(body), "no color leak");
    check(!(after & (A_REVERSE | A_STANDOUT)), "no reverse leak");
    check(PAIR_NUMBER(record) == PAIR_NUMBER(title) && (record & A_REVERSE),
          "original score header pair plus reverse");
    if (COLORS >= 256) {
        check(tf == 153 && tb == 16, "title palette");
        check(bf == 248 && bb == 16, "score body palette");
    } else {
        check(tf == COLOR_CYAN && tb == (COLORS > 17 ? 16 : COLOR_BLACK),
              "basic title palette");
        check(bf == COLOR_WHITE && bb == (COLORS > 17 ? 16 : COLOR_BLACK),
              "basic score body");
    }
    jec_score_style(JEC_NORMAL);
}

/* Same cell drawing path used for monsters and hidden doors/passages.
 * Test both game and temporary windows, including final normal glyph. */
static void
glyphs(WINDOW *win, int y, int colored)
{
    static const int chars[] = { 'M', PASSAGE, DOOR };
    chtype normal, inverted, after, magic, item;
    int i;
    jec_standend(win);
    for (i = 0; i < 3; ++i) {
        check(wmove(win, y, i*3) == OK, "move");
        jec_waddch(win, chars[i]);
        check(jec_standout(win) == OK, "standout");
        jec_waddch(win, chars[i]);
        check(jec_standend(win) == OK, "standend");
        jec_waddch(win, chars[i]);
        normal = mvwinch(win, y, i*3);
        inverted = mvwinch(win, y, i*3+1);
        after = mvwinch(win, y, i*3+2);
        check((normal & A_CHARTEXT) == chars[i] &&
              (inverted & A_CHARTEXT) == chars[i], "glyph unchanged");
        check(highlighted(inverted), "monster/hidden terrain highlight");
        check(PAIR_NUMBER(inverted) == PAIR_NUMBER(normal),
              "highlight preserves glyph palette");
        check(PAIR_NUMBER(after) == PAIR_NUMBER(normal) &&
              !(after & (A_REVERSE | A_STANDOUT)), "standout ends");
        check((PAIR_NUMBER(normal) != 0) == colored, "color mode respected");
    }
    wmove(win, y, 10);
    jec_waddch(win, MAGIC);
    jec_waddch(win, POTION);
    magic = mvwinch(win, y, 10);
    item = mvwinch(win, y, 11);
    check((magic & A_CHARTEXT) == MAGIC &&
          PAIR_NUMBER(magic) == PAIR_NUMBER(item) &&
          !(magic & (A_REVERSE | A_STANDOUT)), "magic detection unchanged");
}

static void
victory(int colored)
{
    chtype banner, accent, after;
    jec_victory();
    mvaddstr(10, 0, "@");
    banner = mvwinch(stdscr, 10, 0);
    jec_victory_accent();
    mvaddstr(10, 2, "A");
    accent = mvwinch(stdscr, 10, 2);
    jec_standend(stdscr);
    mvaddstr(10, 4, "B");
    after = mvwinch(stdscr, 10, 4);
    if (colored) {
        short fg, bg;
        pair(banner, &fg, &bg);
        if (COLORS >= 256) check(fg == 114 && bg == 16, "victory palette");
        pair(accent, &fg, &bg);
        if (COLORS >= 256) check(fg == 221 && bg == 16, "victory accent palette");
        check(!(banner & (A_REVERSE | A_STANDOUT)) &&
              !(accent & (A_REVERSE | A_STANDOUT)), "colored victory unchanged");
    } else {
        check(highlighted(banner) && highlighted(accent), "monochrome victory");
    }
    check(!(after & (A_REVERSE | A_STANDOUT)), "victory style ends");
}

int
main(void)
{
    chtype current, normal, cell;
    initscr();
    check(has_colors(), "color terminal needed");
    Hw = newwin(12, 24, 0, 0);
    check(Hw != NULL, "overlay");
    /* Cover the original-settings startup as well as runtime toggles. */
    Jec_color = FALSE;
    jec_colors();
    current = row(JEC_CURRENT, 5);
    normal = row(JEC_NORMAL, 6);
    check(highlighted(current) && !PAIR_NUMBER(current), "initial monochrome score");
    check(!(normal & (A_REVERSE | A_STANDOUT | A_COLOR)), "initial normal restored");
    glyphs(stdscr, 7, 0);
    glyphs(Hw, 7, 0);
    victory(0);
    check(wrefresh(stdscr) == OK, "initial monochrome refresh");
    Jec_color = TRUE;
    jec_recolor();
    colors();
    glyphs(stdscr, 7, 1);
    glyphs(Hw, 7, 1);
    victory(1);
    check(wrefresh(stdscr) == OK, "colored refresh");
    Jec_color = FALSE;
    jec_recolor();
    cell = mvwinch(stdscr, 7, 1);
    check(highlighted(cell) && !PAIR_NUMBER(cell), "reverse survives color off");
    current = row(JEC_CURRENT, 5);
    normal = row(JEC_NORMAL, 6);
    check(highlighted(current), "monochrome reverse");
    check(!(normal & (A_REVERSE | A_STANDOUT | A_COLOR)), "normal restored");
    glyphs(stdscr, 7, 0);
    glyphs(Hw, 7, 0);
    victory(0);
    check(wrefresh(stdscr) == OK, "monochrome refresh");
    Jec_color = TRUE;
    jec_recolor();
    cell = mvwinch(stdscr, 7, 1);
    check(highlighted(cell) && PAIR_NUMBER(cell), "reverse survives color on");
    colors();
    glyphs(stdscr, 7, 1);
    glyphs(Hw, 7, 1);
    victory(1);
    check(wrefresh(stdscr) == OK, "recolored refresh");
    delwin(Hw);
    endwin();
    puts("score palette PASS");
    return 0;
}
