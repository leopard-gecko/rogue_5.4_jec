/* Windows scalar-aware UTF-8 output. PDCursesMod 4.5.4 waddnstr()
 * decodes through a 16-bit wchar_t, which cannot represent U+1F34E
 * as one value. Its 64-bit chtype can hold the full Unicode scalar.
 * Retain curses' own width/attributes/cursor behavior via waddch(). */
#ifdef _WIN32
#include <curses.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "jec_win_text.h"
#include "unicode_text.h"

/* Once a supplementary scalar has been drawn, refresh may have to
   repaint a row on the VT backend. Ordinary ASCII/BMP games skip it. */
static int nonbmp_seen;

int
jec_win_waddstr(WINDOW *win, const char *text)
{
    size_t left, n;
    uint32_t cp;
    if (!win || !text) return ERR;
    left = strlen(text);
    while (left) {
        n = jrogue_text_scalar(text, left, &cp);
        if (!n) return ERR;
        /* In a nonstandard curses build do not turn a character's high
           bits into color or other attributes. */
        if ((chtype)cp & ~A_CHARTEXT) cp = '?';
        if (cp > 0xffffU) nonbmp_seen = 1;
        if (waddch(win, (chtype)cp) == ERR) return ERR;
        text += n;
        left -= n;
    }
    return OK;
}

int
jec_win_mvwaddstr(WINDOW *win, int y, int x, const char *text)
{
    if (!win || wmove(win, y, x) == ERR) return ERR;
    return jec_win_waddstr(win, text);
}

static int
win_vprintw(WINDOW *win, const char *fmt, va_list ap)
{
    char local[2048], *buf = local;
    va_list copy;
    int n, rc;
    if (!win || !fmt) return ERR;
    va_copy(copy, ap);
    n = vsnprintf(local, sizeof local, fmt, copy);
    va_end(copy);
    if (n < 0) return ERR;
    if ((size_t)n >= sizeof local) {
        buf = malloc((size_t)n + 1);
        if (!buf) return ERR;
        va_copy(copy, ap);
        rc = vsnprintf(buf, (size_t)n + 1, fmt, copy);
        va_end(copy);
        if (rc != n) { free(buf); return ERR; }
    }
    rc = jec_win_waddstr(win, buf);
    if (buf != local) free(buf);
    return rc;
}

int
jec_win_wprintw(WINDOW *win, const char *fmt, ...)
{
    va_list ap;
    int rc;
    va_start(ap, fmt);
    rc = win_vprintw(win, fmt, ap);
    va_end(ap);
    return rc;
}

int
jec_win_mvwprintw(WINDOW *win, int y, int x, const char *fmt, ...)
{
    va_list ap;
    int rc;
    if (!win || wmove(win, y, x) == ERR) return ERR;
    va_start(ap, fmt);
    rc = win_vprintw(win, fmt, ap);
    va_end(ap);
    return rc;
}
/* PDCursesMod VT stores 21-bit characters correctly but its renderer
 * narrows to wchar_t just before UTF-8 encoding. Restore the affected
 * row suffix, not just the emoji: a narrowed glyph can also shift the
 * text after it by a cell. DEC save/restore preserves the position and
 * rendition that the VT renderer's incremental cache expects.
 *
 * The PDC full-width continuation cell is 0x110000; higher values are
 * internal combined-character tokens, not Unicode scalar values.
 * This path supports single scalar emoji, not arbitrary ZWJ clusters.
 * No bytes are sent except through the console's verified VT output.
 */
static void
color_seq(char *buf, size_t cap, int fg, short color)
{
    short r, g, b;
    if (color < 0 || color_content(color, &r, &g, &b) == ERR) {
        snprintf(buf, cap, "%s", fg ? ";39" : ";49");
    } else {
        snprintf(buf, cap, ";%d;2;%d;%d;%d", fg ? 38 : 48,
                 (r*255+500)/1000, (g*255+500)/1000, (b*255+500)/1000);
    }
}

static unsigned
scalar_utf8(unsigned cp, char out[5])
{
    unsigned n, i;
    if (cp < 0x80U) n = 1;
    else if (cp < 0x800U) n = 2;
    else if (cp < 0x10000U) n = 3;
    else n = 4;
    out[n] = 0;
    for (i = n-1; i; --i) { out[i] = (char)(0x80U | (cp & 63U)); cp >>= 6; }
    out[0] = (char)(cp | (n==1 ? 0 : n==2 ? 0xc0U : n==3 ? 0xe0U : 0xf0U));
    return n;
}

void
jec_win_restore_nonbmp(WINDOW *win, void (*send)(const char *),
                      const unsigned char *dirty, int rows)
{
    int h, w, by, bx, cy, cx, y, x, affected, begun = 0;
    char buffer[4096], seq[160], fg[32], bg[32], utf[5];
    size_t used = 0, k;
    chtype cell, attr, oldattr = (chtype)-1;
    unsigned cp;
    short front, back, pair;
    if (!nonbmp_seen || !win || !send) return;
    getmaxyx(win,h,w);
    getbegyx(win,by,bx);
    getyx(win,cy,cx);
    for (y = 0; y < h && by+y < LINES; ++y) {
        if (dirty && y < rows && !dirty[y]) continue;
        affected = 0;
        for (x = 0; x < w && bx+x < COLS; ++x) {
            cell = mvwinch(win,y,x);
            if (cell == (chtype)ERR) continue;
            cp = (unsigned)(cell & A_CHARTEXT);
            if (cp >= 0x10000U && cp <= 0x10ffffU) affected = 1;
            if (!affected || cp >= 0x110000U) continue;
            /* Never emit a control character or split a wide glyph at
               the screen's last column. */
            if (cp < 32U || (cp >= 127U && cp < 160U)) cp = ' ';
            if (cp >= 0x10000U && bx+x == COLS-1) continue;
            if (!begun) { send("\0337"); begun = 1; }
            attr = cell & ~A_CHARTEXT;
            if (attr != oldattr) {
                fg[0] = bg[0] = 0;
                pair = (short)PAIR_NUMBER(cell);
                if (pair && pair_content(pair,&front,&back) == OK) {
                    color_seq(fg,sizeof fg,1,front);
                    color_seq(bg,sizeof bg,0,back);
                }
                snprintf(seq,sizeof seq,"\033[0%s%s%s%s%s%s%s%sm",
                    attr & A_BOLD ? ";1" : "",
                    attr & A_DIM ? ";2" : "",
                    attr & A_ITALIC ? ";3" : "",
                    attr & A_UNDERLINE ? ";4" : "",
                    attr & A_BLINK ? ";5" : "",
                    ((attr & A_REVERSE) || (A_STANDOUT && (attr & A_STANDOUT) == A_STANDOUT)) ? ";7" : "",fg,bg);
                k = strlen(seq);
                if (used+k >= sizeof buffer) { buffer[used] = 0; send(buffer); used = 0; }
                memcpy(buffer+used,seq,k); used += k;
                oldattr = attr;
            }
            /* Absolute positions avoid a narrow glyph shifting its
               successors even when terminal width tables disagree. */
            scalar_utf8(cp,utf);
            snprintf(seq,sizeof seq,"\033[%d;%dH%s",by+y+1,bx+x+1,utf);
            k = strlen(seq);
            if (used+k >= sizeof buffer) { buffer[used]=0; send(buffer); used=0; }
            memcpy(buffer+used,seq,k); used += k;
        }
    }
    (void)wmove(win,cy,cx);
    if (begun) {
        if (used) { buffer[used]=0; send(buffer); }
        send("\0338");
    }
}
#endif
