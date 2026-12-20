/* Windows input: deliver normalized UTF-8 bytes to the existing recorder.
 * Like 5.3 JEC, native console commands use ReadConsoleInputW so waiting
 * for a key cannot cause an implicit curses repaint. Editors also use it
 * to retain supplementary Unicode scalars. PTYs keep curses decoding. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef MOUSE_MOVED
#include <curses.h>
#include <string.h>
#include <wchar.h>
#include "jec_win_console.h"
#include "jec_edit_keys.h"

static unsigned char pending[4];
static unsigned pos, len, repeats;

struct input_state {
    unsigned high, high_count;
    unsigned down_high, down_low;
    int empty_packet;
};
static struct input_state state;

void
jec_win_flush_bytes(void)
{
    pos = len = repeats = 0;
    memset(&state, 0, sizeof state);
}

/* Returns exactly one UTF-8 scalar. Invalid surrogate halves are not
 * emitted or replaced with unrelated characters. */
static unsigned
encode(unsigned cp)
{
    unsigned n, i;
    if (!cp || cp > 0x10ffffU || (cp >= 0xd800U && cp <= 0xdfffU))
        return 0;
    if (cp < 0x80U) { pending[0] = (unsigned char)cp; return 1; }
    if (cp < 0x800U) n = 2;
    else if (cp < 0x10000U) n = 3;
    else n = 4;
    for (i = n - 1; i; --i) {
        pending[i] = (unsigned char)(0x80U | (cp & 63U));
        cp >>= 6;
    }
    pending[0] = (unsigned char)(cp | (n == 2 ? 0xc0U : n == 3 ? 0xe0U : 0xf0U));
    return n;
}

static int
next_byte(void)
{
    int c;
    if (!len) return -1;
    c = pending[pos++];
    if (pos == len) {
        pos = 0;
        if (--repeats == 0) len = 0;
    }
    return c;
}

static int
emit(unsigned cp, unsigned count)
{
    pos = 0;
    len = encode(cp);
    repeats = len ? (count ? count : 1) : 0;
    return next_byte();
}

/* Synthetic editor events use out-of-Unicode values until they are
 * encoded as a single reserved record byte. Real U+00F5..U+00F8 remain
 * ordinary Unicode scalars. */
#define EDIT_EVENT(key) (0x110000U + (key))
static int
emit_edit(unsigned key, unsigned count)
{
    pos = 0;
    pending[0] = (unsigned char)key;
    len = 1;
    repeats = count ? count : 1;
    return next_byte();
}

/* Windows Terminal and IMEs sometimes deliver surrogate halves on
 * KeyUp; accept those only when the corresponding KeyDown did not
 * already supply that half. Normal non-packet KeyUp events are ignored.
 * Recognize key repeats without making an unpaired surrogate visible. */
static int
event_scalar(const KEY_EVENT_RECORD *key, int text, unsigned *cp, unsigned *count)
{
    unsigned c = key->uChar.UnicodeChar;
    unsigned n = key->wRepeatCount ? key->wRepeatCount : 1;
    int down = key->bKeyDown != FALSE;
    int packet = key->wVirtualKeyCode == VK_PACKET ||
                 key->wVirtualKeyCode == VK_PROCESSKEY ||
                 key->wVirtualKeyCode == 0;

    if (down) {
        unsigned special = 0;
        /* A numeric prefix typed with NumLock must remain a digit.
         * Otherwise the navigation keys are ordinary game directions.
         * Editors continue to receive their normalized editing events. */
        if (!text && !(key->wVirtualKeyCode >= VK_NUMPAD1 &&
                       key->wVirtualKeyCode <= VK_NUMPAD9 &&
                       (key->dwControlKeyState & NUMLOCK_ON) &&
                       c >= '1' && c <= '9')) {
            switch (key->wVirtualKeyCode) {
            case VK_LEFT:  case VK_NUMPAD4: special = 'h'; break;
            case VK_DOWN:  case VK_NUMPAD2: special = 'j'; break;
            case VK_UP:    case VK_NUMPAD8: special = 'k'; break;
            case VK_RIGHT: case VK_NUMPAD6: special = 'l'; break;
            case VK_HOME:  case VK_NUMPAD7: special = 'y'; break;
            case VK_PRIOR: case VK_NUMPAD9: special = 'u'; break;
            case VK_END:   case VK_NUMPAD1: special = 'b'; break;
            case VK_NEXT:  case VK_NUMPAD3: special = 'n'; break;
            }
            if (special) {
                if (key->dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED))
                    special &= 0x1f;
                else if (key->dwControlKeyState & SHIFT_PRESSED)
                    special -= 'a' - 'A';
            }
        }
        if (!special) switch (key->wVirtualKeyCode) {
        case VK_BACK: special = 127; break;
        case VK_DELETE: special = text ? EDIT_EVENT(JEC_EDIT_DELETE) : 127; break;
        case VK_LEFT: special = EDIT_EVENT(JEC_EDIT_LEFT); break;
        case VK_RIGHT: special = EDIT_EVENT(JEC_EDIT_RIGHT); break;
        case VK_RETURN: special = '\n'; n = 1; break;
        case VK_ESCAPE: special = 27; n = 1; break;
        case VK_UP: case VK_DOWN:
        case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_INSERT:
            state.high = state.high_count = 0;
            state.empty_packet = 0;
            return 0;
        }
        /* ConPTY can deliver control-key events without a Unicode byte.
           Never mistake AltGr-generated printable text for a control key. */
        if (!special && key->wVirtualKeyCode >= 'A' && key->wVirtualKeyCode <= 'Z' &&
            (key->dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) &&
            !(key->dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) &&
            (!c || (text && key->wVirtualKeyCode == 'U')))
            special = key->wVirtualKeyCode - 'A' + 1;
        if (special) {
            state.high = state.high_count = 0;
            state.empty_packet = 0;
            *cp = special; *count = n;
            return 1;
        }
    }

    if (c >= 0xd800U && c <= 0xdbffU) {
        if (down)
            state.down_high = c;
        else if (state.down_high == c) {
            state.down_high = 0;
            state.empty_packet = 0;
            return 0;
        }
        state.high = c;
        state.high_count = n;
        state.empty_packet = 0;
        return 0;
    }
    if (c >= 0xdc00U && c <= 0xdfffU) {
        if (down)
            state.down_low = c;
        else if (state.down_low == c) {
            state.down_low = 0;
            state.empty_packet = 0;
            return 0;
        }
        state.empty_packet = 0;
        if (!state.high) return 0;
        *cp = 0x10000U + ((state.high - 0xd800U) << 10) + (c - 0xdc00U);
        *count = n < state.high_count ? n : state.high_count;
        state.high = state.high_count = 0;
        return 1;
    }
    if (down && !c) {
        /* A packet with no character can precede an IME release-only
           character. Clear stale duplicate tracking from an older packet. */
        if (packet) {
            state.empty_packet = 1;
            state.down_high = state.down_low = 0;
        }
        return 0;
    }
    if (!down && (!packet || !state.empty_packet || !c)) return 0;
    state.empty_packet = 0;
    state.high = state.high_count = 0;
    if (!c) return 0;
    *cp = c == '\r' ? '\n' : c;
    *count = (*cp == '\n' || *cp == 27) ? 1 : n;
    return 1;
}

/* Returns -2 for an actual non-console handle, -1 for an input error. */
static int
native_byte(int text)
{
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode, n;
    INPUT_RECORD record;
    unsigned cp, count;
    if (!input || input == INVALID_HANDLE_VALUE || !GetConsoleMode(input, &mode))
        return -2;
    /* Apply any pending logical prompt redraw exactly once before waiting,
     * not for each ignored key release/event. No terminal CUP is issued. */
    if (!jec_win_input_window()) return -1;
    for (;;) {
        if (!ReadConsoleInputW(input, &record, 1, &n) || n != 1)
            return -1;
        if (record.EventType != KEY_EVENT) continue;
        if (event_scalar(&record.Event.KeyEvent, text, &cp, &count)) {
            int b = cp >= 0x110000U ? emit_edit(cp - 0x110000U, count) : emit(cp, count);
            if (b >= 0) return b;
        }
    }
}

/* The fallback retains curses decoding (including VT special keys).
 * Its supplementary-character behavior depends on the PDCurses build. */
static int
curses_byte(int text)
{
    wint_t key;
    int rc;
    unsigned cp;
    WINDOW *win;
    for (;;) {
        win = jec_win_input_window();
        if (!win) return -1;
        rc = wget_wch(win, &key);
    again:
        if (rc == ERR) return -1;
        if (rc == KEY_CODE_YES) {
            switch (key) {
            case KEY_BACKSPACE: return 127;
            case KEY_DC: return text ? JEC_EDIT_DELETE : 127;
            case KEY_ENTER: return '\n';
            case KEY_UP: if (!text) return 'k'; break;
            case KEY_DOWN: if (!text) return 'j'; break;
            case KEY_LEFT: return text ? JEC_EDIT_LEFT : 'h';
            case KEY_RIGHT: return text ? JEC_EDIT_RIGHT : 'l';
            }
            continue;
        }
        cp = (unsigned)key;
        if (cp >= 0xd800U && cp <= 0xdbffU) {
            wint_t low;
            rc = wget_wch(win, &low);
            if (rc != OK || low < 0xdc00U || low > 0xdfffU) {
                /* Process the following key without relying on unget_wch,
                   which cannot preserve a curses KEY_CODE_YES result. */
                if (rc == ERR) return -1;
                key = low;
                goto again;
            }
            cp = 0x10000U + ((cp - 0xd800U) << 10) + (low - 0xdc00U);
        }
        if (cp == '\r') cp = '\n';
        rc = emit(cp, 1);
        if (rc >= 0) return rc;
    }
}

int
jec_win_read_text_byte(void)
{
    int c = next_byte();
    if (c >= 0) return c;
    c = native_byte(1);
    return c == -2 ? curses_byte(1) : c;
}

int
jec_win_read_byte(void)
{
    int c = next_byte();
    if (c >= 0) return c;
    c = native_byte(0);
    /* A non-console PTY still needs curses' escape/keypad decoding. */
    if (c != -2) return c;
    memset(&state, 0, sizeof state);
    return curses_byte(0);
}
#endif
