"""File-role and failed restore regressions (Linux wide curses + pexpect).
Usage: python3 tests/file_safety_pty.py ./rogue
All operations use isolated, writable temporary directories.
"""
import os, sys, tempfile, subprocess
from pathlib import Path
import pexpect as px

exe = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "./rogue")
def env(d, lang="en", record=None, opts=""):
    e = dict(os.environ, HOME=d, TERM="xterm-256color", LC_ALL="C.UTF-8",
             ROGUEOPTS="language="+lang+",nocolor,"+opts, SEED="54")
    e.pop("ROGUE_RECORD", None)
    if record is not None: e["ROGUE_RECORD"] = str(record)
    return e

def play(d, lang="en", record=None, opts="", args=()):
    a = px.spawn(exe, list(args), cwd=d, env=env(d,lang,record,opts),
                 dimensions=(24,80), encoding="utf-8", timeout=8)
    a.expect_exact("経験: 1/0" if lang=="ja" else "Exp: 1/0")
    return a

def finish(a, expected=0):
    a.expect(px.EOF)
    output = a.before
    a.close()
    assert a.exitstatus == expected, (a.exitstatus, output)
    return output

def save(a, lang="en", filename="rogue.save"):
    a.send("S"); a.expect_exact(filename); a.send("y"); finish(a)

def quit_game(a, lang="en", failed=False):
    a.send("Q")
    prompt = "本当に終了" if lang=="ja" else "Really quit?"
    more = "--続く--" if lang=="ja" else "--More--"
    while a.expect_exact([prompt, more]) == 1:
        a.send(" ")
    a.send("y"); a.expect_exact("その他のキーで終了]" if lang=="ja" else "to replay]")
    a.send(" "); tail = finish(a)
    failure = "操作記録を書き込めませんでした" if lang=="ja" else "no record of this game could be written"
    assert (failure in tail) == failed, repr(tail)

def reject(d, path, lang="en", opts=""):
    result = subprocess.run([exe,path], cwd=d, env=env(d,lang,opts=opts),
                            stdin=subprocess.DEVNULL, capture_output=True, text=True,
                            timeout=8)
    assert result.returncode==1, (result.returncode,result.stdout,result.stderr)
    assert "Press Enter to exit" not in result.stdout+result.stderr
    assert "リターンを押すと終了します" not in result.stdout+result.stderr
    return result.stdout+result.stderr

for lang in ("en","ja"):
    with tempfile.TemporaryDirectory() as d:
        root = Path(d)
        default = root/"rogue.save"
        reject(d,"-r",lang)
        save(play(d,lang),lang)
        original = default.read_bytes()
        for i, bad in enumerate((b"",b"?",original[:7],original[:50],
                                original[:-1], original[:-1]+bytes([original[-1]^1]))):
            invalid = root/("bad%d.save"%i)
            invalid.write_bytes(bad)
            reject(d,invalid.name,lang)
            assert invalid.read_bytes()==bad
        # Large explicit saved-game pathname cannot be silently shortened.
        long = root/("a"*80+".save")
        long.write_bytes(original)
        reject(d,long.name,lang)
        assert long.read_bytes()==original
        # Directories and FIFOs cannot be read as saved games.
        (root/"directory").mkdir()
        os.mkfifo(root/"fifo")
        reject(d,"directory",lang)
        reject(d,"fifo",lang)
        # Existing default save, an absolute alias and a different file
        # cannot be overwritten by operation recording.
        for rec in ("rogue.save","./rogue.save",default):
            quit_game(play(d,lang,record=rec),lang,failed=True)
            assert default.read_bytes()==original
        other = root/"任意ファイル.rec"
        other.write_bytes(b"keep me\x00")
        quit_game(play(d,lang,record=other.name),lang,failed=True)
        assert other.read_bytes()==b"keep me\x00"
        score = root/"rogue.scr"
        assert score.exists()
        # Score-as-save rejected both as a startup selection and via S.
        before = score.read_bytes()
        reject(d,"rogue.scr",lang)
        reject(d,"-r",lang,"file=./rogue.scr")
        assert score.read_bytes()==before
        a = play(d,lang)
        a.send("S"); a.expect_exact("rogue.save"); a.send("n")
        a.expect_exact("：" if lang=="ja" else "File name:")
        a.send("./rogue.scr\r")
        a.expect_exact("スコアファイルをセーブ先に指定できません" if lang=="ja"
                       else "The score file cannot be used as a save file")
        assert score.read_bytes()==before
        # Refusal returns to the live game; no score changes are made.
        assert a.isalive()
        a.close(force=True)
        # Normal restore still consumes the save. Its selected path remains
        # reserved, even after it has ceased to exist.
        quit_game(play(d,lang,record="./rogue.save",args=("-r",)),lang,failed=True)
        assert not default.exists()
        # A missing configured save and the build default remain reserved
        # even when the other default is selected.
        quit_game(play(d,lang,record="custom.save",opts="file=./custom.save"),lang,failed=True)
        assert not (root/"custom.save").exists()
        quit_game(play(d,lang,record="rogue.save",opts="file=other.save"),lang,failed=True)
        assert not default.exists()
        # Alias through an existing symlinked parent, with a missing leaf.
        (root/"alias").symlink_to(root, target_is_directory=True)
        quit_game(play(d,lang,record="alias/rogue.save"),lang,failed=True)
        assert not default.exists()
        # Verify legitimate operation record, then refuse to overwrite it.
        rec = root/"冒険🍎.rec"
        quit_game(play(d,lang,record=rec.name),lang)
        contents = rec.read_bytes()
        a = px.spawn(exe,[rec.name],cwd=d,env=env(d,lang,record=rec.name),
                     dimensions=(24,80),encoding="utf-8",timeout=8)
        a.expect_exact("The game ends as its file says"); finish(a)
        assert rec.read_bytes()==contents
        quit_game(play(d,lang,record=rec.name),lang,failed=True)
        assert rec.read_bytes()==contents
        print(lang, "missing/truncated/corrupt save, score protection, record collision, normal save/restore and verification PASS",flush=True)
