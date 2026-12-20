"""Exercise command and message cursor targets on Linux/xterm-256color.
The separate win_console_mock exercises the Windows physical cursor adapter.
Usage: python3 tests/cursor_game_pty.py ./rogue
"""
import os
import sys
import tempfile
import pexpect

exe = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else './rogue')
hero = '\x1b[5;75H'

def drain(a):
    a.expect(pexpect.TIMEOUT, timeout=.3)
    return a.before

for lang in ('ja', 'en'):
    ja = lang == 'ja'
    with tempfile.TemporaryDirectory() as d:
        env = dict(os.environ, HOME=d, TERM='xterm-256color',
                   LC_ALL='C.UTF-8', SEED='152', SHELL='/bin/sh',
                   PS1='phase9$ ', ROGUEOPTS='name=Tester,language='+lang+
                   ',nocolor,cursor,inven=clear,noterse')
        env.pop('ROGUE_RECORD', None)
        a = pexpect.spawn(exe, cwd=d, env=env, dimensions=(24,80),
                          encoding='utf-8', timeout=6)
        def check(label):
            tail = drain(a)
            assert hero in tail, (lang, label, repr(tail))
        try:
            a.expect_exact('経験: 1/0' if ja else 'Exp: 1/0')
            drain(a)
            a.send('hhhhhy')
            drain(a)
            a.send('llllll')
            drain(a)
            a.send('rf')
            a.expect_exact('--続く--' if ja else '--More--')
            a.send(' ')
            a.expect_exact('どの持ちものを識別する' if ja else 'Which object do you want to identify?')
            a.send('g')
            a.expect_exact('魔法の地図の巻き物' if ja else 'A scroll of magic mapping')
            check('identify')
            a.send('ea')
            a.expect_exact('うーむ、おいしかった。' if ja else 'Yum, that tasted good')
            check('eat')
            a.send('wd')
            a.expect_exact('短弓 (d)に持ちかえた' if ja else 'You are now wielding a +1,+0 short bow (d)')
            check('wield')
            a.send('i')
            a.expect_exact('--スペースを押してください--' if ja else '--Press space to continue--')
            a.send(' ')
            check('inventory')
            a.send('!')
            a.expect_exact('phase9$ ')
            a.send('exit\r')
            a.expect_exact('リターンを押してください' if ja else 'Press return to continue')
            a.send('\r')
            check('shell return')
            a.send('wc')
            check('wield after shell')
            a.send('i')
            a.expect_exact('--スペースを押してください--' if ja else '--Press space to continue--')
            a.send(' ')
            check('inventory after shell')
            print(lang, 'identify/eat/wield/inventory/shell cursor PASS', flush=True)
        finally:
            a.close(force=True)
