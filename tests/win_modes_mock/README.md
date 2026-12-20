# Windows console mode mock

Run on a Unix C compiler from the source root:

```sh
cc -std=gnu89 -D_WIN32 -Itests/win_modes_mock -Isrc -Ijec -Iwindows \
  windows/jec_win_modes.c tests/win_modes_mock/test.c -o /tmp/rogue-modes-test
/tmp/rogue-modes-test direct
/tmp/rogue-modes-test late
/tmp/rogue-modes-test after-curses
```

These tests model the initial Win32 console being ready or not yet available,
late capture of original settings before curses, refusing to capture altered
settings after curses starts, repeated calls and restoration. They are
not an actual Windows console test.
