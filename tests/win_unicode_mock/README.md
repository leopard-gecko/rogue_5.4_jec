# Windows Unicode adapter mock test
Run from the source root on a Unix host:
```sh
cc -std=gnu89 -Wall -Wextra -Werror -D_WIN32 -Itests/win_unicode_mock -Isrc -Ijec -Iwindows \
  tests/win_unicode_mock/test.c windows/jec_win_input.c windows/jec_win_text.c jec/unicode_text.c \
  -o /tmp/rogue-win-unicode-test
/tmp/rogue-win-unicode-test
```
The fake Win32 and curses functions check the actual adapter implementations
against synthetic events and verify the exact UTF-8 bytes / Unicode scalars.
They do not emulate Windows Terminal, IME, CRT, PDCurses or terminal glyph widths.

Native game commands must bypass wget_wch() on a console, preserve key repeat,
arrows/keypad/numeric prefixes and control events; PTYs retain fallback key
decoding. Supplemental rendering restores the logical and physical cursor
and skips unchanged rows or rows without supplementary characters.
