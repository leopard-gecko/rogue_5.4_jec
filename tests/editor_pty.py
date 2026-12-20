"""Interactive editor integration test, run with a wide ncurses Linux build.
Usage: python tests/editor_pty.py ./rogue
Requires pexpect. Each test uses a new temporary directory.
"""
import os, sys, tempfile, pexpect as px
from pathlib import Path
exe = os.path.abspath(sys.argv[1] if len(sys.argv)>1 else './rogue')
LEFT, RIGHT, DEL = '\x1b[D', '\x1b[C', '\x1b[3~'
UP, DOWN = '\x1b[A', '\x1b[B'
def run(d, lang, opts='', args=(), rec='rec', seed=54, binary=exe):
    env=dict(os.environ, HOME=d, TERM='xterm-256color', LC_ALL='C.UTF-8',
             SEED=str(seed), ROGUE_RECORD=d+'/'+rec, ROGUEOPTS='language='+lang+',nocolor,'+opts)
    a=px.spawn(binary,list(args),cwd=d,env=env,dimensions=(24,80),timeout=6,encoding='utf-8')
    a.delaybeforesend=.04
    return a
def drain(a):
    a.expect(px.TIMEOUT,timeout=.25)
    return a.before
def stat(a,lang):
    a.expect_exact('経験: 1/0' if lang=='ja' else 'Exp: 1/0')
    drain(a)
def menu(a,lang):
    a.send('o')
    a.expect_exact('セーブファイル名' if lang=='ja' else 'Save file')
    return a.before+a.after+drain(a)
def finish(a,status=0):
    a.expect(px.EOF);a.close();assert a.exitstatus==status,(a.exitstatus,a.before)
def quit(a,lang):
    a.send('Q');a.expect_exact('本当に終了' if lang=='ja' else 'Really quit?')
    a.send('y');a.expect_exact('その他のキーで終了]' if lang=='ja' else 'to replay]')
    a.send(' ');finish(a)
for lang in ('ja','en'):
    other='en' if lang=='ja' else 'ja'
    with tempfile.TemporaryDirectory() as d:
        a=run(d,lang,'name=AB🍎C,fruit=果🍎物,file=保存🍎.save')
        stat(a,lang);menu(a,lang)
        # Edit existing player name, not merely a new blank string.
        # Both CSI and SS3 are recognized; modified left also works.
        a.send('\r'*7+UP+DOWN+LEFT+'\x1bOD'+DEL+'⚔'+'\x1b[1;5D'+'\x7f'+RIGHT+'日\r')
        # Existing fruit: insert, delete forward, delete previous emoji.
        a.send(LEFT*2+'り'+RIGHT+DEL+'\b'+'んご🍎\r')
        # Color, cursor, and language; then edit existing filename.
        a.send('\r'*3+LEFT*6+DEL+'⚔\r ')
        stat(a,lang)
        b=menu(a,lang)
        assert 'A⚔日C' in b and '果りんご🍎' in b and '保存⚔.save' in b,repr(b)
        # Escape cancels the current mutation, not the whole session.
        a.send('\r'*7+'\x15不採用\x1b ')
        stat(a,lang);b=menu(a,lang)
        assert 'A⚔日C' in b and '不採用' not in b,repr(b)
        a.send('\x1b ');stat(a,lang)
        a.send('S');a.expect_exact('保存⚔.save');a.send('y');finish(a)
        assert Path(d,'保存⚔.save').is_file()
        # Start with a DIFFERENT default path and language. Edits replay
        # without interpreting terminal special keys again.
        a=run(d,other,'file=別の名前.save',args=('保存⚔.save',),rec='resumed')
        stat(a,other);b=menu(a,other)
        assert 'A⚔日C' in b and '果りんご🍎' in b,repr(b)
        a.send('\x1b ');stat(a,other)
        assert not Path(d,'保存⚔.save').exists()
        quit(a,other)
        for l in ('ja','en'):
            a=run(d,l,args=(d+'/resumed',),rec='verify')
            a.expect_exact('The game ends as its file says');finish(a)
        print(lang,'existing text, CSI/SS3, move/insert/delete, Escape, Unicode filename, save/restore/replay PASS',flush=True)
    with tempfile.TemporaryDirectory() as d:
        # Default localized fruit: append a Japanese/English suffix,
        # replay with the opposite startup language.
        a=run(d,lang,'name=Tester')
        stat(a,lang);menu(a,lang)
        a.send('\r'*8+LEFT+'⚔\r'+'\r'*4+' ')
        stat(a,lang);b=menu(a,lang)
        expected='ネバネバか⚔び' if lang=='ja' else 'slime-mol⚔d'
        assert expected in b,repr(b)
        a.send('\x1b ');stat(a,lang)
        a.send('S');a.expect_exact('rogue.save');a.send('y');finish(a)
        assert Path(d,'rogue.save').is_file() and Path(d,'rogue.scr').is_file()
        a=run(d,other,args=('-r',));stat(a,other);b=menu(a,other)
        assert not Path(d,'rogue.save').exists()
        assert expected in b,repr(b)
        a.send('\x1b ');stat(a,other);quit(a,other)
        for l in ('ja','en'):
            a=run(d,l,args=(d+'/rec',),rec='verify')
            a.expect_exact('The game ends as its file says');finish(a)
        print(lang,'localized initial fruit, opposite-language reconstruction and replay PASS',flush=True)
    with tempfile.TemporaryDirectory() as d:
        # Existing filename from different ROGUEOPTS: previous-field
        # decision remains deterministic even if initial bytes differ.
        a=run(d,lang,'name=Tester,file=two.save')
        stat(a,lang);menu(a,lang)
        a.send('\r'*12+LEFT*20+DEL*20+'-') # empty, then previous row
        drain(a)
        a.send('\r'+'\x15'+('界'*24)+'.save\r ')
        stat(a,lang)
        a.send('S');a.expect_exact('界'*12);a.send('y');finish(a)
        path='界'*24+'.save'
        assert Path(d,path).is_file()
        a=run(d,other,'name=Other,file=some-long-file-name.save',args=(path,),rec='again')
        stat(a,other);quit(a,other)
        a=run(d,lang,args=(d+'/again',),rec='verify')
        a.expect_exact('The game ends as its file says');finish(a)
        print(lang,'long pathname, scrolling and recorded previous-field decision PASS',flush=True)
