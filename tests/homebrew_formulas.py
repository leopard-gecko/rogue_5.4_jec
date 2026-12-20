"""Verify source/archive coupling, tag/URL/version, checksums and rejection of invalid inputs."""
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "scripts/generate-homebrew-formulas.py"
ARCHIVE = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / "rogue-src.tar.gz"
sha = hashlib.sha256(ARCHIVE.read_bytes()).hexdigest()

with tempfile.TemporaryDirectory() as tmp:
    out = Path(tmp) / "formulas"

    def generate(tag, repo, source=ARCHIVE, ok=True):
        result = subprocess.run([sys.executable, str(SCRIPT), "--repository", repo,
                                 "--tag", tag, "--source", str(source), "--output-dir", str(out)],
                                capture_output=True, text=True)
        assert (result.returncode == 0) == ok, result.stdout + result.stderr

    for tag, repo in (("v001", "example/rogue_5.4_jec"), ("v042", "other-owner/rogue")):
        generate(tag, repo)
        assert sorted(p.name for p in out.iterdir()) == ["rogue54-wizard.rb", "rogue54.rb"]
        for filename, cls, exe in (("rogue54.rb", "Rogue54", "rogue54"),
                                   ("rogue54-wizard.rb", "Rogue54Wizard", "rogue54-wizard")):
            text = (out / filename).read_text()
            assert text.startswith(f"class {cls} < Formula\n")
            assert f'url "https://github.com/{repo}/releases/download/{tag}/rogue-src.tar.gz"' in text
            assert f'version "5.4jec.{tag[1:]}"' in text
            assert 'version_scheme 1' in text
            assert "conflicts_with" not in text
            assert f'sha256 "{sha}"' in text
            assert 'system "make", "PROGRAM=rogue", "FILEDIR=."' in text
            assert f'system "#{{bin}}/{exe}", "-s"' in text
            assert 'testpath/"rogue.scr"' in text
            assert ("-DMASTER" in text) == (exe == "rogue54-wizard")
            assert f'bin.install "rogue" => "{exe}"' in text
            assert not re.search(r"@[A-Z_]+@", text)
            if shutil.which("ruby"):
                subprocess.run(["ruby", "-c", str(out / filename)], check=True)
    baseline = {p.name: p.read_bytes() for p in out.iterdir()}
    for tag in ("v1", "v0001", "v001/next", "v００１", "v001;echo"):
        generate(tag, "example/rogue", ok=False)
    for repo in ("example", "https://github.com/example/rogue", "example/..", 'example/rogue"x'):
        generate("v001", repo, ok=False)
    generate("v001", "example/rogue", Path(tmp) / "missing.tar.gz", ok=False)
    bad = Path(tmp) / "rogue-src.tar.gz"
    bad.write_bytes(b"not a tarball")
    generate("v001", "example/rogue", bad, ok=False)
    assert baseline == {p.name: p.read_bytes() for p in out.iterdir()}
print("PASS: exact source archive SHA-256, Formula names, tag/URL/version, shared data basename and rejected invalid inputs")
