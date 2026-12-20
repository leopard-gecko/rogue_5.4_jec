# Windows console adapter mock test
On a Unix C compiler, from the source root:
```sh
cc -std=gnu89 -D_WIN32 -Itests/win_console_mock -Isrc -Ijec -Iwindows \
    windows/jec_win_console.c tests/win_console_mock/test.c -o /tmp/rogue-console-test
/tmp/rogue-console-test
```
Tests the Win32/curses call ordering, curses-owned coordinates after message,
status, room and overlay redraw, the current input window, dirty/moved
prompt refresh, leaveok, hidden-to-visible cursor, shell resume and resize.
Ordinary redraws must never issue a physical cursor position call or a CUP
escape of their own. The fake curses renderer itself positions the cursor.
The handoff cases include a recognized launcher with several clients, an
attached shell, redirected input, missing client or process enumeration,
delayed console connection and asynchronous VT resize.
This is an adapter mock, not a Windows Terminal or PDCurses renderer test.
