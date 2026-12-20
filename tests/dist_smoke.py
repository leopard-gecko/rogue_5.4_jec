"""Check archives made by make dist.src / make dist.win.
Usage: python3 tests/dist_smoke.py [source-root] [windows-program]
No third-party packages are required.
"""
import pathlib
import re
from html.parser import HTMLParser
import html
import stat
import struct
import sys
import tarfile
import zipfile
from win_resources import verify_resources

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".")
program = sys.argv[2] if len(sys.argv) > 2 else "rogue"
prefix = "Rogue54_JEC/"
with zipfile.ZipFile(root / "rogue-src.zip") as z:
    assert z.testzip() is None
    zip_files = {n: z.read(n) for n in z.namelist() if not n.endswith("/")}
    for n in ("configure", "settings.sh", "scripts/dist.sh"):
        assert (z.getinfo(prefix+n).external_attr >> 16) & stat.S_IXUSR, n
with tarfile.open(root / "rogue-src.tar.gz") as t:
    assert all(m.isfile() or m.isdir() for m in t.getmembers())
    tar_files = {m.name: t.extractfile(m).read() for m in t.getmembers() if m.isfile()}
    for n in ("configure", "settings.sh", "scripts/dist.sh"):
        assert t.getmember(prefix+n).mode & stat.S_IXUSR, n
assert tar_files == zip_files, "source ZIP and tar.gz differ"
for n in zip_files:
    assert n.startswith(prefix)
    assert not any(part in (".obj", ".winobj", "config.mk", "__pycache__") or part.startswith(".dist.") for part in n.split("/")), n
    assert not n.endswith((".save", ".scr", ".rec", ".exe", ".o", ".zip", ".tar.gz", ".pyc")), n
assert {prefix+n for n in ("LICENSE.TXT", "Makefile", "Makefile.win",
                           "windows/README_ja.txt", "windows/README_en.txt",
                           "windows/rogue.ico", "windows/rogue.rc", "tests/win_resources.py",
                           "tests/editor_pty.py", "tests/win_modes_mock/test.c",
                           "tests/cursor_game_pty.py", "tests/win_console_mock/test.c",
                           "src/jec_win_modes.c", "scripts/dist.sh",
                           "scripts/generate-homebrew-formulas.py", "tests/homebrew_formulas.py", "tests/homebrew_pty.py", "tests/wizard_replay_pty.py",
                           "homebrew/templates/rogue.rb.in", "homebrew/templates/rogue-wizard.rb.in")} <= zip_files.keys()
for name in ("build.yml", "build-core.yml", "prepare-release.yml", "release-core.yml"):
    path = ".github/workflows/"+name
    assert zip_files[prefix+path] == (root/path).read_bytes(), path
docs = ("README.md", "README_mac_linux_ja.md", "README_mac_linux_en.md",
        "README_windows_ja.md", "README_windows_en.md",
        "windows/README_ja.txt", "windows/README_en.txt",
        "docs/BUILD_windows_ja.md", "docs/BUILD_windows_en.md",
        "rogue_ja.html", "rogue_en.html", "rogue_ja.txt", "rogue_en.txt",
        "LICENSE.TXT")
for name in docs:
    assert prefix+name in zip_files, name
    assert zip_files[prefix+name] == (root/name).read_bytes(), name
for name in docs:
    if not name.endswith(".md"):
        continue
    for target in re.findall(r"\]\(([^)]+)\)", zip_files[prefix+name].decode("utf-8")):
        if "://" not in target and not target.startswith("#"):
            assert (root/name).parent.joinpath(target).is_file(), (name, target)
assert prefix+"LICENSE" not in zip_files
assert prefix+"THIRD_PARTY_NOTICES.txt" not in zip_files
assert prefix+"scripts/generate_guides.py" not in zip_files
license_text = zip_files[prefix+"LICENSE.TXT"].decode("utf-8")
for notice in ("Michael Toy, Ken Arnold, Glenn Wichman",
               "Nicholas J. Kisseberth", "David Burren",
               "leopardgecko", "PDCursesMod"):
    assert notice in license_text, notice

class GuideLinks(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = []
        self.anchors = set()
    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if "id" in attrs:
            self.anchors.add(attrs["id"])
        if tag == "a" and "name" in attrs:
            self.anchors.add(attrs["name"])
        if tag == "a" and "href" in attrs:
            self.links.append(attrs["href"])
options = ("terse", "flush", "jump", "seefloor", "passgo", "score",
           "inven", "name", "fruit", "color", "cursor", "language", "file")
for lang in ("ja", "en"):
    raw = zip_files[prefix+f"rogue_{lang}.html"].decode("utf-8")
    txt = zip_files[prefix+f"rogue_{lang}.txt"].decode("utf-8")
    assert f'<html lang="{lang}">' in raw
    assert '<meta charset="utf-8">' in raw.lower()
    parser = GuideLinks()
    parser.feed(raw)
    assert all((n[1:] in parser.anchors if n.startswith("#") else prefix+n in zip_files)
               for n in parser.links if "://" not in n)
    assert re.findall(r"^([a-z]+) *\[", txt, re.M)[-len(options):] == list(options)
    assert re.findall(r"^([1-9]|10)\. {2}", txt, re.M) == [str(n) for n in range(1,11)]
    assert "retired single-" not in txt and "廃止された識別" not in raw
    for value in ("rogue.save", "score", "rogue -r", "rogue save_file"):
        assert value in txt
    if lang == "en":
        pre = re.search(r"<pre>(.*?)</pre>", raw, re.S).group(1)
        assert html.unescape(pre).strip() == txt.split("Version-specific additions and revisions:")[0].strip()
    else:
        assert all(f'id="{i:02}"' in raw for i in range(1, 11))
        assert re.findall(r'<b>([a-z]+)</b> *\[', raw)[-len(options):] == list(options)
print("PASS: source contents, permissions, one license, guide chapters and options, documentation links, no build/data files")

folder = "Rogue 5.4/"
with zipfile.ZipFile(root / (program+"-windows.zip")) as z:
    assert z.testzip() is None
    files = {n: z.read(n) for n in z.namelist() if not n.endswith("/")}
guide_names = {"ja": "【運命の洞窟】への案内書.html",
               "en": "A Guide to the Dungeons of Doom.html"}
assert set(files) == {folder+n for n in (program+".exe", program+"_original.exe", "README_ja.txt", "README_en.txt",
                                        "LICENSE.TXT", *guide_names.values())}, set(files)
assert files[folder+"LICENSE.TXT"] == zip_files[prefix+"LICENSE.TXT"]
for lang in ("ja", "en"):
    doc = zip_files[prefix+f"rogue_{lang}.html"].decode("utf-8")
    doc = doc.replace("rogue.save", program+".save").replace("rogue.scr", program+".scr")
    for suffix in (" -r", " -s", " &minus;s", " save_file", " <i>save_file"):
        doc = doc.replace("rogue"+suffix, program+suffix)
    assert files[folder+guide_names[lang]] == doc.encode("utf-8")
    raw = files[folder+"README_"+lang+".txt"]
    assert raw.startswith(b"\xef\xbb\xbf")
    assert b"\n" not in raw.replace(b"\r\n", b"")
    doc = raw.decode("utf-8-sig")
    assert doc.splitlines()[0].startswith("Rogue 5.4 JEC")
    assert guide_names[lang] in doc
    assert not re.search(r"rogue_(ja|en)\.(html|txt)", doc)
    assert all(program+suffix in doc for suffix in (".exe", ".save", ".scr"))
    assert program+"_original.exe" in doc
    # References in the delivered README must match staged filenames exactly.
    expected = zip_files[prefix+"windows/README_"+lang+".txt"].decode("utf-8")
    names = {"rogue_original.exe": program+"_original.exe", "rogue.exe": program+".exe",
             "rogue.save": program+".save", "rogue.scr": program+".scr"}
    expected = re.sub(r"rogue(?:_original\.exe|\.exe|\.save|\.scr)",
                      lambda m: names[m.group()], expected)
    assert doc == expected.replace("\n", "\r\n")
for basename, original in ((program, False), (program+"_original", True)):
    ex = files[folder+basename+".exe"]
    assert ex[:2] == b"MZ"
    pe = struct.unpack_from("<I", ex, 0x3c)[0]
    assert ex[pe:pe+4] == b"PE\0\0"
    assert struct.unpack_from("<H", ex, pe+4)[0] == 0x8664
    assert struct.unpack_from("<H", ex, pe+24)[0] == 0x20b
    assert struct.unpack_from("<H", ex, pe+24+68)[0] == 3  # console
    # dist.sh separately compares the generated settings.h for both builds.
    assert (program+".scr").encode()+b"\0" in ex
    assert (program+"_original.scr").encode()+b"\0" not in ex
    assert b"rogue 31/03/85 wizard\0" not in ex
    verify_resources(ex, zip_files[prefix+"windows/rogue.ico"], basename, original=original)
print("PASS: single ZIP, both PE x64 executables, shared data paths and documentation")
