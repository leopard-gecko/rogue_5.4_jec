# Windows launch menu checks

Run from the source root on Linux (UTF-8 locale):

```sh
cc -std=gnu89 -D_WIN32 -Wall -Wextra -Werror \
 -Itests/win_launch_mock -Isrc -Ijec -Iwindows windows/jec_win_launch.c \
 tests/win_launch_mock/test.c -o /tmp/rogue-launch-test
/tmp/rogue-launch-test
```

Tests the real menu control flow with mock Windows console classification,
file attributes, dialog, UTF-8 conversions and error-prompt policy (including redirected stderr, replay continuation, and Enter/EOF). The actual native Windows
dialog and terminal input need real-machine verification.
