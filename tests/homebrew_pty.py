"""Check the standard and wizard-capable binaries, without entering wizard mode."""
import os
from pathlib import Path
import sys
import tempfile

import pexpect

binaries = [str(Path(p).resolve()) for p in sys.argv[1:3]]
assert len(binaries) == 2
with tempfile.TemporaryDirectory() as d:
    path = Path(d)
    env = dict(os.environ, HOME=d, TERM="xterm-256color", LC_ALL="C.UTF-8",
               ROGUEOPTS="language=en,nocolor", SEED="54")
    env.pop("ROGUE_RECORD", None)

    def launch(binary, args=(), expected="Exp: 1/0"):
        p = pexpect.spawn(binary, list(args), cwd=d, env=env,
                          dimensions=(24, 80), encoding="utf-8", timeout=10)
        p.expect_exact(expected)
        return p

    def finish(p, status=0):
        p.expect(pexpect.EOF)
        p.close()
        assert p.exitstatus == status, (p.exitstatus, p.before)

    for binary, other in (binaries, binaries[::-1]):
        p = launch(binary)
        p.send("S")
        p.expect_exact("rogue.save")
        p.send("y")
        finish(p)
        data = (path / "rogue.save").read_bytes()
        # Original 5.4 uses distinct internal save identifiers for MASTER builds.
        # Same basename must never imply cross-edition restore compatibility.
        finish(launch(other, ("-r",), "Sorry, saved game is out of date."), 1)
        assert (path / "rogue.save").read_bytes() == data
        p = launch(binary, ("-r",))
        assert not (path / "rogue.save").exists()
        p.send("Q")
        p.expect_exact("Really quit?")
        p.send("y")
        p.expect_exact("to replay]")
        # Re-exec must find the renamed installed binary.
        p.send("r")
        p.expect_exact("Exp: 1/0")
        p.send("Q")
        p.expect_exact("Really quit?")
        p.send("y")
        p.expect_exact("to replay]")
        p.send(" ")
        finish(p)
        score = (path / "rogue.scr").read_bytes()
        finish(launch(other, ("-s",), "Top Ten Scores:"))
        assert (path / "rogue.scr").read_bytes() == score
        for basename in ("rogue-wizard", "rogue54", "rogue54-wizard"):
            assert not list(path.glob(basename + ".*")), basename
print("PASS: both Homebrew build variants, same-edition restore, cross-edition rejection without data loss, replay and shared scores")
