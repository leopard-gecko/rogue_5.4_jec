"""Check standard / original-defaults editions with wide ncurses and pexpect.
Usage: python3 tests/edition_pty.py ./regular ./original
Build both from the same sources with the same data basename, using
-DJEC_ORIGINAL_DEFAULTS only for the original-settings executable.
"""
import os
import sys
import tempfile
from pathlib import Path
import pexpect

standard, original = (str(Path(p).resolve()) for p in sys.argv[1:3])


def launch(binary, directory, opts="", args=()):
    # The locale need not be installed: language selection reads the token
    # and the game falls back to C.UTF-8 for actual UTF-8 processing.
    env = dict(os.environ, HOME=directory, TERM="xterm-256color",
               LC_ALL="ja_JP.UTF-8", ROGUEOPTS=opts, SEED="54")
    env.pop("ROGUE_RECORD", None)
    return pexpect.spawn(binary, list(args), cwd=directory, env=env,
                          dimensions=(24, 80), timeout=10, encoding="utf-8")


def menu(a, ja, color, cursor):
    a.expect_exact("経験: 1/0" if ja else "Exp: 1/0")
    a.send("o")
    for key, value in (("passgo", False), ("color", color), ("cursor", cursor)):
        word = ("有効(T)" if value else "無効(F)") if ja else ("True" if value else "False")
        a.expect_exact(f'("{key}"): {word}')
    a.expect_exact('("language"): '+("日本語(J)" if ja else "English(E)"))
    a.expect_exact('("file"): rogue.save')
    a.send("\x1b ")
    a.expect_exact("経験: 1/0" if ja else "Exp: 1/0")


def finish(a):
    a.expect(pexpect.EOF)
    a.close()
    assert a.exitstatus == 0, (a.exitstatus, a.before)


def save(a):
    a.send("S")
    a.expect_exact("rogue.save")
    a.send("y")
    finish(a)


def quit_game(a, ja):
    a.send("Q")
    a.expect_exact("本当に終了" if ja else "Really quit?")
    a.send("y")
    a.expect_exact("その他のキーで終了]" if ja else "to replay]")
    a.send(" ")
    finish(a)


with tempfile.TemporaryDirectory() as d:
    # Original and standard must use the same filenames in both directions.
    a = launch(standard, d)
    menu(a, True, True, False)
    save(a)
    assert Path(d, "rogue.save").is_file()
    a = launch(original, d, args=("-r",))
    menu(a, False, False, True)
    assert not Path(d, "rogue.save").exists()
    save(a)
    a = launch(standard, d, args=("-r",))
    menu(a, True, True, False)
    assert not Path(d, "rogue.save").exists()
    quit_game(a, True)
    assert Path(d, "rogue.scr").is_file()
    score = Path(d, "rogue.scr").read_bytes()
    a = launch(original, d, args=("-s",))
    finish(a)
    assert Path(d, "rogue.scr").read_bytes() == score
    assert not list(Path(d).glob("*_original.*"))
    print("PASS: defaults, save/restore across editions in both directions, shared score listing")

with tempfile.TemporaryDirectory() as d:
    # Explicit preferences take precedence over either build's defaults.
    a = launch(original, d, "language=auto,color,nocursor")
    menu(a, True, True, False)
    quit_game(a, True)
    a = launch(standard, d, "language=en,nocolor,cursor")
    menu(a, False, False, True)
    quit_game(a, False)
    print("PASS: ROGUEOPTS language=auto/en, color/nocolor and cursor/nocursor override defaults")
