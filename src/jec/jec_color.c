/* Rogue 5.4 display adapter. Palette derived from 5.4.5 JEC (LICENSE.TXT).
 * Never inspect the dungeon here: only color the visible character. */
#include <curses.h>
#include "rogue.h"
#include "jec_win_console.h"

#ifdef JEC_ORIGINAL_DEFAULTS
bool Jec_color = FALSE;
#else
bool Jec_color = TRUE;
#endif
static int ready, active;
enum { TEXT = 1, HERO_INK, ITEM, TILE, WALL, PATH, EXIT_INK, HAZARD,
       FIRE, ICE, BOLT, STONE, STAR, GRASS, WIN, TITLE, SCORE_HEADER,
       GRAVE_TEXT, SCORE_TEXT, SPECIES };
static const short ink[] = { 0, 250, 254, 180, 248, 145, 242, 173, 161,
    210, 153, 222, 243, 253, 28, 114, 221, 153, 248, 248,
    51,144,223,46,130,70,252,108,231,112,166,49,207,
    123,153,20,189,214,34,131,245,33,59,160,117,99 };
static const short basic[] = { 0, 7,7,3,7,7,6,3,1,1,6,3,7,7,2,2,3,6,7,7,
    6,3,3,2,3,2,7,2,7,2,1,6,5,6,6,4,7,3,2,1,7,6,7,1,6,5 };

#ifdef _WIN32
/* PDCursesMod's first eight indices are not necessarily ANSI order.
 * Use the 5.4.5 approach: explicit xterm RGB for the whole palette. */
static const short ansi_to_pdc[8] = {
    COLOR_BLACK, COLOR_RED, COLOR_GREEN, COLOR_YELLOW,
    COLOR_BLUE, COLOR_MAGENTA, COLOR_CYAN, COLOR_WHITE
};
static void
win_palette(void)
{
    static const unsigned char steps[] = {0,95,135,175,215,255};
    int i, r, g, b, n;
    if (!can_change_color()) return;
    for (i=16; i < 256 && i < COLORS; ++i) {
        if (i < 232) {
            n=i-16; r=steps[n/36]; g=steps[(n/6)%6]; b=steps[n%6];
        } else r=g=b=8+(i-232)*10;
        if (i==17) b=64;
        init_color(i, (r*1000+127)/255, (g*1000+127)/255, (b*1000+127)/255);
    }
}
#endif

static int
role(int c)
{
    if (c >= 'A' && c <= 'Z')
        return SPECIES + c - 'A';
    switch (c) {
    case PLAYER: return HERO_INK;
    case FLOOR: case STAIRS: return TILE;
    case '-': case '|': return WALL;
    case PASSAGE: return PATH;
    case DOOR: return EXIT_INK;
    case TRAP: return HAZARD;
    case MAGIC: case GOLD: case POTION: case SCROLL: case FOOD: case WEAPON:
    case ARMOR: case AMULET: case RING: case STICK: return ITEM;
    default: return TEXT;
    }
}

static int
enable(void)
{
    int i, navy;
#ifdef _WIN32
    static int initialized;
    if (!initialized) {
        if (!has_colors() || start_color() == ERR) return 0;
        (void)use_default_colors();
        win_palette();
        initialized = 1;
    }
#endif
    if (!Jec_color) return 0;
    if (ready) return 1;
#ifndef _WIN32
    if (!has_colors() || start_color() == ERR) return 0;
#ifdef NCURSES_VERSION
    use_default_colors();
#endif
#endif
    if (COLORS < 8 || COLOR_PAIRS < SPECIES + 26) return 0;
    if (COLORS > 17 && can_change_color() && isatty(STDOUT_FILENO)) {
        (void)init_color(16, 0, 0, 0);
        (void)init_color(17, 0, 0, 250);
    }
    for (i = TEXT; i < SPECIES + 26; ++i) {
        navy = i >= SPECIES || i == HERO_INK || i == ITEM || i == TILE ||
            (i >= HAZARD && i <= BOLT);
        if (init_pair(i, COLORS >= 256 ? ink[i] :
#ifdef _WIN32
                     ansi_to_pdc[basic[i]],
#else
                     basic[i],
#endif
                     COLORS > 17 ? (navy ? 17 : 16) : COLOR_BLACK) == ERR)
            return 0;
    }
    return ready = 1;
}

void
jec_window_background(WINDOW *win)
{
    chtype bg = ' ' | (active ? COLOR_PAIR(TEXT) : 0);
    if (!win) return;
    wbkgd(win, bg);
    wattrset(win, bg & A_COLOR);
}

static void
background(void)
{
    jec_window_background(stdscr);
    jec_window_background(Hw);
    clearok(stdscr, TRUE);
}

void
jec_colors(void)
{
    active = enable();
    if (active) background();
}

/* Keep exploration history, disguises and the RNG intact on option changes. */
void
jec_recolor(void)
{
    int y, x, oy, ox, h, w, next = enable();
    chtype cell;
    if (next == active) return;
    getyx(stdscr, oy, ox);
    getmaxyx(stdscr, h, w);
    active = next;
    background();
    if (Hw) werase(Hw);
    for (y = 0; y < h; ++y)
        for (x = 0; x < w; ++x) {
            short pair = 0;
            cell = mvwinch(stdscr, y, x);
            if (cell == (chtype)ERR) continue;
            if (active)
                pair = y > 0 && y < LINES - 1 && x < COLS
                     ? role(cell & A_CHARTEXT) : TEXT;
            mvwchgat(stdscr, y, x, 1, cell & A_ATTRIBUTES & ~A_COLOR,
                     pair, NULL);
        }
    move(oy, ox);
}

int
jec_waddch(WINDOW *win, int c)
{
    chtype glyph = (unsigned char)c;
    if (active) {
        glyph |= COLOR_PAIR(role(glyph));
#ifdef _WIN32
        /* PDCursesMod may skip window attributes for a glyph that already
         * contains a color pair. Carry reverse explicitly without replacing
         * the glyph's semantic palette (e.g. detected monsters). */
        glyph |= getattrs(win) & A_REVERSE;
#endif
    }
    return waddch(win, glyph);
}

int
jec_addch(int c)
{
    return jec_waddch(stdscr, c);
}

int
jec_mvaddch(int y, int x, int c)
{
    if (move(y, x) == ERR) return ERR;
    return jec_addch(c);
}

chtype
jec_ray(const char *name)
{
    if (!active) return 0;
    return COLOR_PAIR(!strcmp(name, "flame") ? FIRE :
                      !strcmp(name, "ice") ? ICE : BOLT);
}

void
jec_grave(void)
{
    if (active) attrset(COLOR_PAIR(STONE));
}

void
jec_ground(int col)
{
    int x, y, c;
    if (!active) return;
    attrset(COLOR_PAIR(GRAVE_TEXT));
    /* The original outline includes fixed words. Match the later fields. */
    for (y = 2; y <= 8; ++y)
        for (x = col; x < COLS; ++x) {
            c = mvinch(y, x) & A_CHARTEXT;
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
                mvchgat(y, x, 1, A_NORMAL, GRAVE_TEXT, NULL);
        }
    for (x = col; x < COLS; ++x) {
        if ((mvinch(11, x) & A_CHARTEXT) == '*')
            mvchgat(11, x, 1, A_NORMAL, STAR, NULL);
        if ((mvinch(12, x) & A_CHARTEXT) != ' ')
            mvchgat(12, x, 1, A_NORMAL, GRASS, NULL);
    }
}

/* PDCursesMod VT may not render its separate A_STANDOUT bit as reverse.
 * Keep the original standout semantics, but explicitly select the supported
 * reverse attribute on Windows (as in 5.4.5 JEC).  A_NORMAL ends the full
 * standout style, just as wstandend does.  Both stdscr and Hw use this path. */
int
jec_standout(WINDOW *win)
{
#ifdef _WIN32
    return wattrset(win, A_REVERSE);
#else
    return wstandout(win);
#endif
}

int
jec_standend(WINDOW *win)
{
#ifdef _WIN32
    return wattrset(win, A_NORMAL);
#else
    return wstandend(win);
#endif
}

void
jec_victory(void)
{
    if (active) attrset(COLOR_PAIR(WIN));
    else jec_standout(stdscr);
}

void
jec_victory_accent(void)
{
    if (active) attrset(COLOR_PAIR(TITLE));
}

/* Both headings share cyan; reverse that same pair for the new record.
 * Normal scores match the grave's inscriptions. */
static const short score_pair[] = { TEXT, SCORE_HEADER, SCORE_HEADER, SCORE_TEXT, SCORE_HEADER };

void
jec_score_style(enum jec_score_part part)
{
    if (active)
        attrset(COLOR_PAIR(score_pair[part]) |
                (part == JEC_CURRENT ? A_REVERSE : A_NORMAL));
    else if (part == JEC_CURRENT)
        jec_standout(stdscr);
    else if (part == JEC_NORMAL)
        jec_standend(stdscr);
}

void
jec_listing_style(enum jec_score_part part, int count)
{
    if (count < 8 || part > JEC_ROW) return;
    if (part == JEC_NORMAL)
        fputs("\033[0m", stdout);
    else if (count >= 256)
        printf("\033[38;5;%d;48;5;16m", ink[score_pair[part]]);
    else
        printf("\033[%d;40m", 30 + basic[score_pair[part]]);
}

/* Prime the physical screen on color entry and full redraw. As in 5.4.5
 * JEC, publish a blank frame before the dungeon. A separate window
 * keeps the live map intact on restore, shell return and option changes.
 * The caller already filtered out replay frames. */
#undef wrefresh
WINDOW *
jec_prepare_screen(WINDOW *win)
{
    WINDOW *blank;
    int h, w;
#ifndef _WIN32
    int y;
#endif
    int prime = jec_terminal_mode(active);
#ifndef _WIN32
    if (!active || !isatty(STDOUT_FILENO)) return win;
#endif
    if (win == curscr) prime = TRUE;
#if defined(is_cleared) || defined(_WIN32)
    /* Also cover a new level or returning from a full-screen menu.
     * Overlays and ordinary movement must remain incremental. */
    if (win == stdscr && (is_cleared(stdscr) || is_cleared(curscr)))
        prime = TRUE;
#endif
    if (!prime) return win;
    getmaxyx(stdscr, h, w);
    blank = newwin(h, w, 0, 0);
    if (!blank) return win;

    /* curscr is the physical cache and will become blank as well. */
    if (win == curscr) win = stdscr;
    jec_window_background(blank);
    werase(blank);
    clearok(blank, TRUE);
#ifdef _WIN32
    if (jec_win_refresh(blank, FALSE) == OK) {
#else
    if (wrefresh(blank) == OK) {
#endif
#ifndef _WIN32
        /* A terminal may use its profile color for ED/EL. On ANSI color
         * terminals write real spaces from (1,1), even if curses thought
         * the prefix was already blank. CUP cancels deferred wrap. */
        fputs(COLORS > 17 ? "\033[48;5;16m" : "\033[40m", stdout);
        for (y = 1; y <= h; ++y) {
            int n = w;
            if (y == h && tigetflag("xenl") != 1) --n;
            printf("\033[%d;1H%*s", y, n, "");
            if (n != w) fputs("\033[K", stdout);
        }
        fputs("\033[H\033[39;49m", stdout);
        fflush(stdout);
        /* Do not let a second clear undo the physical fill. */
#else
        /* The VT backend owns cursor coordinates and physical output. */
#endif
        clearok(win, FALSE);
        touchwin(win);
    }
    delwin(blank);
    return win;
}
