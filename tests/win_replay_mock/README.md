# Windows replay regression checks

From the source root, on Unix, test the actual replay function against
mock Windows API functions (no Windows runtime needed):

```sh
cc -std=gnu89 -D_WIN32 -Wall -Wextra -Werror \
  -Itests/win_replay_mock -Isrc -Ijec -Iwindows windows/jec_win_replay.c \
  tests/win_replay_mock/test.c -o /tmp/rogue-replay-test
/tmp/rogue-replay-test
```

The mock checks synchronous wait mode, repeated replays without nesting,
child status, process-local Ctrl+C/Break handling, console mode boundaries,
Unicode/space/UNC paths, length limits and errors.

Native probe, from MSYS2 UCRT64 on Windows, with PDCursesMod headers installed:

```sh
mkdir -p '再プレイ Rogue 5.4'
gcc -I/ucrt64/include/pdcurses -DPDC_WIDE=1 \
  windows/jec_win_replay.c tests/win_replay_native.c -lshell32 \
  -o '再プレイ Rogue 5.4/replay_probe.exe'
'./再プレイ Rogue 5.4/replay_probe.exe'
```

Expect three PASS lines: both successive children verify the original
process is still alive and its executable path is parsed correctly;
the supervisor finishes only after the second child exits normally.
This also runs in Windows CI. The game itself should be tested by launching
from PowerShell in Windows Terminal, replaying with r/R, moving and
repeating the replay, then quitting. PowerShell should return to its
prompt only at the final exit. Repeat by double-clicking the executable.
