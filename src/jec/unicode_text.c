/* Common UTF-8 editing boundaries and terminal display-width estimates.
 * Copyright (c) 2026 leopardgecko. See LICENSE.TXT.
 *
 * Handles UTF-8 strictly and the extended-grapheme rules important to
 * console editing: combining marks, variation selectors, emoji modifiers,
 * regional-indicator flag pairs, keycaps and pictographic ZWJ sequences.
 * Also handles CRLF and conjoining Hangul Jamo.  It is a deliberately
 * compact subset of Unicode UAX #29, not a complete segmenter for all
 * scripts (notably Indic conjunct clusters).  Actual glyph shaping and
 * emoji column widths still depend on the terminal and font (UAX #11).
 *
 * No locale changes, external libraries or platform-specific calls.
 */
#include "unicode_text.h"
#include <stdint.h>
#include <string.h>

struct u_range { uint32_t lo, hi; };

static int
in_ranges(uint32_t c, const struct u_range *r, size_t count)
{
    size_t i;
    for (i = 0; i < count; ++i)
        if (c >= r[i].lo && c <= r[i].hi)
            return 1;
    return 0;
}
#define IN(c, r) in_ranges((c), (r), sizeof(r) / sizeof((r)[0]))

/* A selected set of Grapheme_Cluster_Break=Extend ranges, including all
 * combining and emoji components used by Rogue's names and fruit strings.
 * Unlisted script-specific marks may still be separate editing units. */
static const struct u_range extend_ranges[] = {
    {0x0300,0x036f}, {0x0483,0x0489}, {0x0591,0x05bd},
    {0x05bf,0x05bf}, {0x05c1,0x05c2}, {0x05c4,0x05c5},
    {0x0610,0x061a}, {0x064b,0x065f}, {0x0670,0x0670},
    {0x06d6,0x06ed}, {0x0711,0x0711}, {0x0730,0x074a},
    {0x07a6,0x07b0}, {0x0900,0x0902}, {0x093a,0x093c},
    {0x0941,0x0948}, {0x094d,0x094d}, {0x0951,0x0957},
    {0x0962,0x0963}, {0x0981,0x0981}, {0x09bc,0x09bc},
    {0x09c1,0x09c4}, {0x09cd,0x09cd}, {0x0a01,0x0a02},
    {0x0a3c,0x0a3c}, {0x0a41,0x0a42}, {0x0a47,0x0a48},
    {0x0a4b,0x0a4d}, {0x0abc,0x0abc}, {0x0ac1,0x0ac8},
    {0x0acd,0x0acd}, {0x0b3c,0x0b3c}, {0x0b3f,0x0b3f},
    {0x0b41,0x0b44}, {0x0b4d,0x0b4d}, {0x0c3e,0x0c40},
    {0x0c46,0x0c48}, {0x0c4a,0x0c4d}, {0x0d41,0x0d44},
    {0x0d4d,0x0d4d}, {0x0e31,0x0e31}, {0x0e34,0x0e3a},
    {0x0e47,0x0e4e}, {0x0eb1,0x0eb1}, {0x0eb4,0x0ebc},
    {0x0ec8,0x0ecd}, {0x0f71,0x0f84}, {0x0f86,0x0f87},
    {0x102d,0x1030}, {0x1032,0x1037}, {0x1039,0x103a},
    {0x135d,0x135f}, {0x1712,0x1714}, {0x1732,0x1734},
    {0x1752,0x1753}, {0x1772,0x1773}, {0x17b4,0x17b5},
    {0x17b7,0x17bd}, {0x17c6,0x17c6}, {0x17c9,0x17d3},
    {0x180b,0x180f}, {0x1a17,0x1a18}, {0x1ab0,0x1aff},
    {0x1dc0,0x1dff}, {0x200c,0x200c}, {0x20d0,0x20ff}, {0x302a,0x302f},
    {0x3099,0x309a}, {0xfe00,0xfe0f}, {0xfe20,0xfe2f},
    {0x1f3fb,0x1f3ff}, {0xe0020,0xe007f}, {0xe0100,0xe01ef}
};

static int
is_extend(uint32_t cp)
{
    return IN(cp, extend_ranges);
}

static int
is_ri(uint32_t cp)
{
    return cp >= 0x1f1e6 && cp <= 0x1f1ff;
}

static int
is_pictographic(uint32_t cp)
{
    /* Emoji-oriented subset of Extended_Pictographic; false positives
     * here only affect otherwise unusual ZWJ editing sequences. */
    return (cp >= 0x1f000 && cp <= 0x1faff) ||
           (cp >= 0x2300 && cp <= 0x23ff) ||
           (cp >= 0x2600 && cp <= 0x27bf) ||
           cp == 0x00a9 || cp == 0x00ae || cp == 0x203c ||
           cp == 0x2049 || cp == 0x2122 || cp == 0x2139 ||
           cp == 0x3030 || cp == 0x303d || cp == 0x3297 || cp == 0x3299;
}

static int
is_control(uint32_t cp)
{
    return cp < 0x20 || (cp >= 0x7f && cp <= 0x9f);
}

/* GB6-GB8: conjoining Hangul Jamo and Hangul syllables. */
static int
hangul_class(uint32_t cp)
{
    if ((cp >= 0x1100 && cp <= 0x115f) ||
        (cp >= 0xa960 && cp <= 0xa97c)) return 1; /* L */
    if ((cp >= 0x1160 && cp <= 0x11a7) ||
        (cp >= 0xd7b0 && cp <= 0xd7c6)) return 2; /* V */
    if ((cp >= 0x11a8 && cp <= 0x11ff) ||
        (cp >= 0xd7cb && cp <= 0xd7fb)) return 3; /* T */
    if (cp >= 0xac00 && cp <= 0xd7a3)
        return ((cp - 0xac00) % 28 == 0) ? 4 : 5; /* LV, LVT */
    return 0;
}

static int
hangul_join(int a, int b)
{
    return (a == 1 && (b == 1 || b == 2 || b == 4 || b == 5)) ||
           ((a == 2 || a == 4) && (b == 2 || b == 3)) ||
           ((a == 3 || a == 5) && b == 3);
}

/* Decode one Unicode scalar or consume one invalid byte as U+FFFD.
 * Never reads past limit and rejects overlong encodings and surrogates. */
static size_t
read_scalar(const unsigned char *s, size_t at, size_t limit, uint32_t *cp)
{
    uint32_t value;
    unsigned int count, i;
    unsigned char first;

    first = s[at];
    if (first < 0x80) { *cp = first; return at + 1; }
    if (first >= 0xc2 && first <= 0xdf) { value = first & 0x1f; count = 2; }
    else if (first >= 0xe0 && first <= 0xef) { value = first & 0x0f; count = 3; }
    else if (first >= 0xf0 && first <= 0xf4) { value = first & 7; count = 4; }
    else { *cp = 0xfffd; return at + 1; }
    if (limit - at < count) { *cp = 0xfffd; return at + 1; }
    for (i = 1; i < count; i++)
    {
        unsigned char b = s[at + i];
        if ((b & 0xc0) != 0x80) { *cp = 0xfffd; return at + 1; }
        value = (value << 6) | (b & 0x3f);
    }
    if ((count == 2 && value < 0x80) ||
        (count == 3 && value < 0x800) ||
        (count == 4 && value < 0x10000) ||
        (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
    { *cp = 0xfffd; return at + 1; }
    *cp = value;
    return at + count;
}

size_t
jrogue_text_scalar(const char *text, size_t bytes, uint32_t *cp)
{
    if (!text || !bytes || !cp) return 0;
    return read_scalar((const unsigned char *)text, 0, bytes, cp);
}

/* Return the end of a cluster whose start is a known byte boundary. */
static size_t
cluster_end(const unsigned char *s, size_t at, size_t limit)
{
    uint32_t first, cp, previous;
    size_t next = read_scalar(s, at, limit, &first);
    int last_ep = is_pictographic(first);
    int zwj_after_ep = 0;
    int ri_count = is_ri(first) ? 1 : 0;
    int hc = hangul_class(first);

    previous = first;
    while (next < limit)
    {
        size_t end = read_scalar(s, next, limit, &cp);
        int hc_next = hangul_class(cp);

        if (previous == '\r' && cp == '\n') { /* GB3 */ }
        else if (is_control(previous) || is_control(cp)) break;
        else if (hangul_join(hc, hc_next)) { /* GB6-GB8 */ }
        else if (is_extend(cp)) { /* GB9 (includes modifiers, VS, tags) */ }
        else if (cp == 0x200d) { /* GB9 */ }
        else if (zwj_after_ep && is_pictographic(cp)) { /* GB11 */ }
        else if (ri_count == 1 && is_ri(cp)) { /* GB12/13 */ }
        else break;

        if (cp == 0x200d)
            zwj_after_ep = last_ep;
        else if (!is_extend(cp))
        {
            zwj_after_ep = 0;
            last_ep = is_pictographic(cp);
        }
        if (is_ri(cp)) ri_count++;
        else ri_count = 0;
        previous = cp;
        hc = hc_next;
        next = end;
    }
    return next;
}

size_t
jrogue_text_next(const char *text, size_t pos)
{
    size_t start = 0, len;
    if (!text) return 0;
    len = strlen(text);
    if (pos >= len) return len;
    while (start < len)
    {
        size_t end = cluster_end((const unsigned char *)text, start, len);
        if (end > pos) return end;
        start = end;
    }
    return len;
}

size_t
jrogue_text_prev(const char *text, size_t pos)
{
    size_t start = 0, len;
    if (!text || pos == 0) return 0;
    len = strlen(text);
    if (pos > len) pos = len;
    while (start < len)
    {
        size_t end = cluster_end((const unsigned char *)text, start, len);
        if (end >= pos) return start;
        start = end;
    }
    return start;
}

size_t
jrogue_text_prefix(const char *text, size_t max_bytes)
{
    size_t start = 0, len;
    if (!text) return 0;
    len = strlen(text);
    if (max_bytes >= len) return len;
    while (start < len)
    {
        size_t end = cluster_end((const unsigned char *)text, start, len);
        if (end > max_bytes) break;
        start = end;
    }
    return start;
}

static int
scalar_cells(uint32_t cp)
{
    if (cp == 0x200d || is_extend(cp)) return 0;
    if (cp < 0x1100) return 1;
    if ((cp >= 0x1100 && cp <= 0x115f) ||
        (cp >= 0x2329 && cp <= 0x232a) ||
        (cp >= 0x2e80 && cp <= 0xa4cf) ||
        (cp >= 0xac00 && cp <= 0xd7a3) ||
        (cp >= 0xf900 && cp <= 0xfaff) ||
        (cp >= 0xfe10 && cp <= 0xfe6f) ||
        (cp >= 0xff01 && cp <= 0xff60) ||
        (cp >= 0xffe0 && cp <= 0xffe6) ||
        (cp >= 0x1f000 && cp <= 0x1faff) ||
        (cp >= 0x20000 && cp <= 0x3fffd)) return 2;
    return 1;
}

static int
cluster_cells(const unsigned char *s, size_t start, size_t end)
{
    int width = 0, ri = 0, ep = 0, vs16 = 0, keycap = 0, zwj = 0;
    while (start < end)
    {
        uint32_t cp;
        int w;
        start = read_scalar(s, start, end, &cp);
        if (is_ri(cp)) ri++;
        if (is_pictographic(cp)) ep = 1;
        if (cp == 0xfe0f) vs16 = 1;
        if (cp == 0x20e3) keycap = 1;
        if (cp == 0x200d) zwj = 1;
        w = scalar_cells(cp);
        if (w > width) width = w;
    }
    /* One emoji grapheme occupies two cells, not the sum of its parts. */
    if (ri >= 2 || keycap || (vs16 && ep) || (zwj && ep)) return 2;
    return width;
}

int
jrogue_text_width_n(const char *text, size_t max_bytes)
{
    size_t start = 0, len;
    int cells = 0;
    if (!text) return 0;
    len = strlen(text);
    while (start < len)
    {
        size_t end = cluster_end((const unsigned char *)text, start, len);
        if (end > max_bytes) break;
        cells += cluster_cells((const unsigned char *)text, start, end);
        start = end;
    }
    return cells;
}

int
jrogue_text_width(const char *text)
{
    return text ? jrogue_text_width_n(text, strlen(text)) : 0;
}

/* Keep a complete-grapheme prefix within a terminal column budget.
 * Use the same cell-width rules as option input and cursor placement. */
size_t
jrogue_text_prefix_cells(const char *text, int max_cells)
{
    const unsigned char *s = (const unsigned char *)text;
    size_t start = 0, len;
    int used = 0;

    if (!text || max_cells < 0)
        return 0;
    len = strlen(text);
    while (start < len)
    {
        size_t end = cluster_end(s, start, len);
        int width = cluster_cells(s, start, end);
        if (width > max_cells - used)
            break;
        used += width;
        start = end;
    }
    return start;
}

/* Keep fixed item information after a player-supplied label visible.
 * Check BOTH columns and bytes: old saved labels can be arbitrarily long,
 * while the terminal and the destination have separate limits. */
void
jrogue_text_append_labeled(char *dst, size_t dst_size, int max_cells,
                            const char *before, const char *label,
                            const char *after)
{
    size_t used_bytes, before_bytes, after_bytes, label_bytes;
    size_t room_bytes, kept, by_bytes;
    int room_cells, dots;
    int clipped;

    if (!dst || dst_size == 0)
        return;
    if (!before) before = "";
    if (!label) label = "";
    if (!after) after = "";
    used_bytes = strlen(dst);
    if (used_bytes >= dst_size)
        return;
    before_bytes = strlen(before);
    after_bytes = strlen(after);
    if (before_bytes > dst_size - used_bytes - 1 ||
        after_bytes > dst_size - used_bytes - 1 - before_bytes)
        return;                 /* Do not truncate the fixed text. */

    room_bytes = dst_size - used_bytes - before_bytes - after_bytes - 1;
    room_cells = max_cells - jrogue_text_width(dst) -
                 jrogue_text_width(before) - jrogue_text_width(after);
    if (room_cells < 0)
        room_cells = 0;
    label_bytes = strlen(label);
    clipped = (label_bytes > room_bytes ||
               jrogue_text_width(label) > room_cells);
    if (!clipped)
    {
        kept = label_bytes;
        dots = 0;
    }
    else
    {
        /* Prefer three dots, but a very tight budget may fit fewer. */
        dots = room_cells < 3 ? room_cells : 3;
        if ((size_t)dots > room_bytes)
            dots = (int)room_bytes;
        kept = jrogue_text_prefix_cells(label, room_cells - dots);
        by_bytes = jrogue_text_prefix(label, room_bytes - (size_t)dots);
        if (kept > by_bytes)
            kept = by_bytes;
    }

    memcpy(dst + used_bytes, before, before_bytes);
    used_bytes += before_bytes;
    memcpy(dst + used_bytes, label, kept);
    used_bytes += kept;
    while (dots-- > 0)
        dst[used_bytes++] = '.';
    memcpy(dst + used_bytes, after, after_bytes);
    dst[used_bytes + after_bytes] = '\0';
}


/* Use the same locale-independent, grapheme-aware terminal-cell widths
 * for messages, scores, filenames and option editing on every platform. */
int
mbstrlen(const char *mysrc)
{
    return jrogue_text_width(mysrc);
}

/* Replace malformed bytes and terminal controls without growing the buffer. */
void
jec_clean_message(char *text)
{
    unsigned char *s = (unsigned char *)text;
    size_t i = 0, end, len = strlen(text);
    uint32_t cp;
    while (i < len) {
        end = read_scalar(s, i, len, &cp);
        if (is_control(cp) || (cp == 0xfffd && end == i + 1))
            memset(s + i, '?', end - i);
        i = end;
    }
}
