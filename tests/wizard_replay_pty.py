"""Test successful command-line wizard authentication and replay on Linux.

Build only in a temporary directory; replace the password hash in that test
copy. The release sources, real hash, binaries and game files are untouched.
Optional make assignments are for local compiler/library overrides.
"""
import ctypes
import ctypes.util
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

import pexpect

ROOT = Path(__file__).resolve().parent.parent
password = "phase8"
crypt = ctypes.CDLL(ctypes.util.find_library("crypt")).crypt
crypt.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
crypt.restype = ctypes.c_char_p
test_hash = crypt(password.encode(), b"mT").decode()

with tempfile.TemporaryDirectory() as work:
    build = Path(work) / "build"
    build.mkdir(parents=True)
    for name in ("Makefile", "settings.sh"):
        shutil.copy2(ROOT / name, build)
    for directory in ("src", "jec", "windows"):
        (build / directory).mkdir()
        for p in (ROOT / directory).iterdir():
            if p.suffix in (".c", ".h"):
                shutil.copy2(p, build / directory)
    p = build / "src/rogue.h"
    text, n = re.subn(r'(#define\s+PASSWD\s+)"[^"]+"',
                      r'\g<1>"' + test_hash + '"', p.read_text())
    assert n == 1
    p.write_text(text)
    cmd = ["make", "-j2", "PROGRAM=rogue", "FILEDIR=.",
           "CFLAGS=-O2 -DMASTER", *sys.argv[1:]]
    result = subprocess.run(cmd, cwd=build, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    assert result.returncode == 0, result.stdout
    exe = build / "rogue54-wizard"
    (build / "rogue").rename(exe)
    for lang in ("en", "ja"):
        d = Path(work) / lang
        d.mkdir()
        env = dict(os.environ, HOME=str(d), TERM="xterm-256color",
                   LC_ALL="C.UTF-8", ROGUEOPTS=f"language={lang},nocolor",
                   SEED="54")
        env.pop("ROGUE_RECORD", None)
        a = pexpect.spawn(str(exe), [""], cwd=d, env=env,
                          dimensions=(24, 80), encoding="utf-8", timeout=10)
        ja = lang == "ja"
        status = "経験: 1/0" if ja else "Exp: 1/0"
        quit_prompt = "本当に終了" if ja else "Really quit?"
        replay_prompt = "その他のキーで終了]" if ja else "to replay]"
        a.expect_exact("魔法使いの合言葉は？" if ja else "Wizard's password:")
        a.sendline(password)
        a.expect_exact(status)
        a.send("C")
        a.expect_exact("アイテムの種類：" if ja else "Type of item:")
        a.send("!")
        a.expect_exact("どの'!'を作る？" if ja else "Which ! do you want?")
        a.send("0")
        a.send("Q")
        a.expect_exact(quit_prompt)
        a.send("y")
        a.expect_exact(replay_prompt)
        a.send("r")
        a.expect_exact(status)
        # Replay starts a new game using the same executable without the
        # consumed wizard argument, as in the existing replay policy.
        a.send("Q")
        a.expect_exact(quit_prompt)
        a.send("y")
        a.expect_exact(replay_prompt)
        a.send(" ")
        a.expect(pexpect.EOF)
        a.close()
        assert a.exitstatus == 0
        print(f"PASS: authenticated wizard, replay with the original executable ({lang})")
