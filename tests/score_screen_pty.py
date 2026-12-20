"""Integration check: colors emitted by the real tombstone/score screen."""
import os
import re
import sys
import tempfile
import pexpect

exe = os.path.abspath(sys.argv[1])


def style_at(frame, token):
    pos = frame.index(token)
    fg = bg = None
    rev = False
    for match in re.finditer(rb"\x1b\[([0-9;]*)m", frame[:pos]):
        values = [int(v or 0) for v in match.group(1).split(b";")]
        while values:
            n = values.pop(0)
            if n == 0:
                fg = bg = None
                rev = False
            elif n == 7:
                rev = True
            elif n == 27:
                rev = False
            elif n == 39:
                fg = None
            elif n == 49:
                bg = None
            elif n in (38, 48) and len(values) >= 2 and values[0] == 5:
                color = values[1]
                values = values[2:]
                if n == 38:
                    fg = color
                else:
                    bg = color
            elif 30 <= n <= 37:
                fg = n - 30
            elif 40 <= n <= 47:
                bg = n - 40
    return fg, bg, rev


with tempfile.TemporaryDirectory() as home:
    for name, seed, lang, opt in (("First", 54, "en", "color"),
                                   ("Second", 55, "ja", "color"),
                                   ("Third", 56, "en", "nocolor"),
                                   ("Fourth", 57, "ja", "nocolor")):
        env = dict(os.environ, HOME=home, TERM="xterm-256color",
                   LC_ALL="C.UTF-8", ROGUEOPTS=f"language={lang},name={name},{opt}",
                   SEED=str(seed))
        app = pexpect.spawn(exe, ["-d"], cwd=home, env=env,
                            dimensions=(24, 80), timeout=10)
        app.expect_exact(("その他のキーで終了]" if lang == "ja" else
                          "to replay]").encode())
        b = app.before
        # Restrict name lookups to the score list, not the grave.
        title = ("トップテン スコア:" if lang == "ja" else "Top Ten Scores:").encode()
        columns = ("得点 名前" if lang == "ja" else "Score Name").encode()
        scores = b[b.index(title):]
        expected = (153, 16, False) if opt == "color" else (None, None, False)
        assert style_at(b, title) == expected
        assert style_at(b, columns) == expected
        # Keep all preceding SGRs when checking a score row.
        def row_style(token):
            start = b.index(title) + scores.index(token)
            return style_at(b[:start] + b"CHECKTOK", b"CHECKTOK")
        assert row_style(name.encode() + b":") == ((153, 16, True) if opt == "color" else (None, None, True))
        if name != "First":
            assert row_style(b"First:") == ((248, 16, False) if opt == "color" else (None, None, False))
        if name in ("Third", "Fourth"):
            assert row_style(b"Second:") == (None, None, False)
        if name == "Fourth":
            assert row_style(b"Third:") == (None, None, False)
        assert style_at(b, b"[r" if lang == "ja" else b"[Hit any key") == ((250, 16, False) if opt == "color" else (None, None, False))
        app.send(" ")
        app.expect(pexpect.EOF)
        app.close()
        assert app.exitstatus == 0
        print(lang, opt, "score screen PASS")
