#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "windows.h"
#include "curses.h"
#include "jec_win_text.h"
#include "jec_edit_keys.h"
#include "unicode_text.h"

int jec_win_read_byte(void);
int jec_win_read_text_byte(void);
void jec_win_flush_bytes(void);
static INPUT_RECORD input[128];
static unsigned ipos, ilen;
static int console = 1;
static WINDOW window;
static struct { int rc; wint_t c; } fallback[64];
static unsigned fpos, flen, input_checks;
static chtype output[5000];
static unsigned olen;
int LINES=24,COLS=80;
static chtype screen[2][8];
static char vt[4096];
chtype mvwinch(WINDOW *w,int y,int x) { w->y=y; w->x=x; return screen[y][x]; }
int pair_content(short p,short *f,short *b) { assert(p==1); *f=248; *b=16; return OK; }
int color_content(short c,short *r,short *g,short *b)
{
    *r=*g=*b=(c==248?658:0); return OK;
}
static void send(const char *s) { assert(strlen(vt)+strlen(s)<sizeof vt); strcat(vt,s); }


HANDLE GetStdHandle(DWORD id) { assert(id == STD_INPUT_HANDLE); return (HANDLE)&window; }
BOOL GetConsoleMode(HANDLE h, DWORD *mode) { assert(h); *mode = 0; return console; }
BOOL ReadConsoleInputW(HANDLE h, INPUT_RECORD *out, DWORD count, DWORD *n)
{
    assert(h && count == 1);
    if (ipos == ilen) { *n = 0; return FALSE; }
    *out = input[ipos++]; *n = 1; return TRUE;
}
WINDOW *jec_win_input_window(void) { ++input_checks; return &window; }
int wget_wch(WINDOW *w, wint_t *c)
{
    assert(w == &window);
    if (fpos == flen) return ERR;
    *c = fallback[fpos].c;
    return fallback[fpos++].rc;
}
int waddch(WINDOW *w, chtype c)
{
    assert(w == &window); assert(olen < sizeof output / sizeof output[0]);
    output[olen++] = c; return OK;
}
int wmove(WINDOW *w, int y, int x)
{
    assert(w == &window);
    if (y < 0 || x < 0) return ERR;
    w->y = y; w->x = x; return OK;
}
static void reset(void)
{
    jec_win_flush_bytes(); ipos = ilen = fpos = flen = olen = input_checks = 0; console = 1;
}
static void ev(int down, unsigned c, unsigned vk, unsigned repeat, unsigned mods)
{
    KEY_EVENT_RECORD *k;
    assert(ilen < sizeof input / sizeof input[0]);
    input[ilen].EventType = KEY_EVENT;
    k = &input[ilen++].Event.KeyEvent;
    memset(k, 0, sizeof *k);
    k->bKeyDown = down; k->uChar.UnicodeChar = c;
    k->wVirtualKeyCode = vk; k->wRepeatCount = repeat; k->dwControlKeyState = mods;
}
static void packet(int down, unsigned c) { ev(down,c,VK_PACKET,1,0); }
static void expect(const char *s)
{
    while (*s) assert(jec_win_read_text_byte() == (unsigned char)*s++);
    assert(jec_win_read_text_byte() == -1);
    assert(ipos == ilen);
}
static void fev(int rc, wint_t c)
{
    fallback[flen].rc=rc; fallback[flen++].c=c;
}
int main(void)
{
    unsigned i;
    char longstr[2201];
    reset();
    ev(1,0x968e,0,1,0); ev(0,0x968e,0,1,0);
    packet(1,0x2694); packet(0,0x2694);
    packet(1,0xd83c); packet(0,0xd83c); packet(1,0xdf4e); packet(0,0xdf4e);
    ev(1,'A','A',3,0); ev(1,0,VK_RETURN,3,0);
    expect("階⚔🍎AAA\n");
    reset();
    packet(1,0xd83c); packet(1,0xdf4e); packet(0,0xd83c); packet(0,0xdf4e);
    packet(1,0xd83c); packet(1,0xdf4e); packet(0,0xd83c); packet(0,0xdf4e);
    expect("🍎🍎");
    reset();
    packet(1,0); packet(0,0xd83c); packet(1,0); packet(0,0xdf4e);
    packet(1,0); packet(0,0x65e5);
    expect("🍎日");
    reset();
    packet(1,0xd83c); packet(0,0xdf4e); packet(0,0xd83c);
    packet(1,0); packet(0,0xd83c); packet(1,0xdf4e); packet(0,0xdf4e);
    expect("🍎🍎");
    reset();
    ev(1,0xd83c,VK_PACKET,3,0); ev(1,0xdf4e,VK_PACKET,3,0);
    packet(0,0xd83c); packet(0,0xdf4e);
    expect("🍎🍎🍎");
    reset();
    packet(1,0xd83c); ev(1,'X','X',1,0); packet(1,0xdf4e);
    ev(1,0,VK_UP,1,0); ev(1,0,VK_LEFT,2,0); ev(0,0,VK_LEFT,1,0); ev(1,0,VK_RIGHT,1,0);
    ev(1,0,VK_BACK,2,0); ev(1,0,VK_DELETE,1,0);
    ev(1,0,'U',1,LEFT_CTRL_PRESSED);
    ev(1,0x20ac,'U',1,LEFT_CTRL_PRESSED | RIGHT_ALT_PRESSED);
    ev(1,0,VK_ESCAPE,2,0);
    expect("X\xf5\xf5\xf6\177\177\xf7\025€\033");
    reset();
    packet(1,0xd83c); packet(1,0xdf4e);
    assert(jec_win_read_text_byte() == 0xf0);
    jec_win_flush_bytes();
    ev(1,'!',0,1,0);
    expect("!");
    reset(); console=0;
    fev(KEY_CODE_YES,KEY_LEFT); fev(OK,0xd83c); fev(OK,0xdf4e);
    fev(OK,0xd83c); fev(KEY_CODE_YES,KEY_DC); fev(OK,0xd83c); fev(OK,27);
    expect("\xf5" "🍎\xf7\033");
    reset();
    packet(1,0x00f5); packet(1,0x00f6); packet(1,0x00f7);
    expect("õö÷");
    reset(); console=0;
    fev(KEY_CODE_YES,KEY_LEFT); fev(KEY_CODE_YES,KEY_DOWN); fev(KEY_CODE_YES,KEY_UP); fev(KEY_CODE_YES,KEY_RIGHT);
    assert(jec_win_read_byte()=='h'); assert(jec_win_read_byte()=='j');
    assert(jec_win_read_byte()=='k'); assert(jec_win_read_byte()=='l');
    assert(jec_win_read_byte()==-1);
    /* Native game commands and prompts bypass wget_wch, preserve repeat
       counts, arrows, keypad numbers, and Ctrl/Shift navigation. */
    reset();
    ev(1, 'w', 'W', 1, 0); ev(0, 'w', 'W', 1, 0);
    ev(1, 'd', 'D', 1, 0); ev(1, 'i', 'I', 1, 0);
    ev(1, ' ', 0, 1, 0);
    ev(1, 0, VK_LEFT, 2, 0); ev(1, 0, VK_UP, 1, SHIFT_PRESSED);
    ev(1, 0, VK_RIGHT, 1, LEFT_CTRL_PRESSED);
    ev(1, '4', VK_NUMPAD4, 1, NUMLOCK_ON);
    ev(1, 0, VK_NUMPAD7, 1, 0);
    ev(1, 0, 'P', 1, LEFT_CTRL_PRESSED);
    ev(1, 0, VK_DELETE, 1, 0); ev(1, 0, VK_RETURN, 1, 0);
    {
        const char *commands="wdi hhK\0144y\020\177\n";
        while (*commands) assert(jec_win_read_byte()==(unsigned char)*commands++);
        assert(jec_win_read_byte()==-1 && fpos==0 && ipos==ilen);
        assert(input_checks>0);
    }
    reset();
    ev(1,'w','W',1,0);
    packet(1,0xd83c); packet(1,0xdf4e);
    ev(1,0,VK_ESCAPE,1,0);
    assert(jec_win_read_byte()=='w');
    expect("🍎\033");
    reset();
    assert(jec_win_waddstr(&window,"日本⚔🍎A")==OK);
    assert(olen==5 && output[0]==0x65e5 && output[1]==0x672c && output[2]==0x2694 && output[3]==0x1f34e && output[4]=='A');
    olen=0;
    assert(jec_win_mvwprintw(&window,2,3,"%s%d","🍎",42)==OK);
    assert(window.y==2 && window.x==3 && olen==3 && output[0]==0x1f34e && output[1]=='4' && output[2]=='2');
    olen=0;
    assert(jec_win_wprintw(&window,"%s","\xf0\x80\x80\x80")==OK);
    assert(olen==4); for(i=0;i<olen;i++) assert(output[i]==0xfffd);
    olen=0;
    memset(longstr,'z',2200); longstr[2200]=0;
    assert(jec_win_wprintw(&window,"%s%s",longstr,"🍎")==OK);
    assert(olen==2201 && output[2200]==0x1f34e);
    assert(jec_win_mvwaddstr(&window,-1,0,"x")==ERR);
    assert(jec_win_waddstr(&window,NULL)==ERR);
    assert(jrogue_text_width("⚔")==1 && jrogue_text_width("🍎")==2);
    /* Actual VT repair: color and correct positions beyond the emoji. */
    window.rows=2; window.cols=8; window.by=3; window.bx=7;
    window.y=1; window.x=2;
    for(i=0;i<8;i++) { screen[0][i]=' '; screen[1][i]='.'; }
    screen[0][0]='A';
    screen[0][1]=0x1f34e | ((chtype)1<<32) | A_REVERSE;
    screen[0][2]=0x110000; /* PDC wide-character continuation */
    screen[0][3]='B' | ((chtype)1<<32) | A_REVERSE;
    screen[0][4]=0x65e5; screen[0][5]=0x110000;
    jec_win_restore_nonbmp(&window,send,NULL,2);
    assert(strncmp(vt,"\0337",2)==0 && strstr(vt,"\033[0;7;38;2;168;168;168;48;2;0;0;0m"));
    assert(strstr(vt,"\033[4;9H🍎") && strstr(vt,"\033[4;11HB") && strstr(vt,"\033[4;12H日"));
    assert(!strstr(vt,"\033[4;10H") && !strstr(vt,"\033[4;13H") && !strstr(vt,"\033[5;"));
    assert(strcmp(vt+strlen(vt)-2,"\0338")==0 && window.y==1 && window.x==2);
    {
        const unsigned char dirty[2]={0,1};
        vt[0]=0; jec_win_restore_nonbmp(&window,send,dirty,2);
        assert(!*vt && window.y==1 && window.x==2);
    }
    screen[0][1]=' '; vt[0]=0;
    jec_win_restore_nonbmp(&window,send,NULL,2); assert(!*vt); 
    puts("PASS: native event adaptation, UTF-8 byte stream, fallback keys, and Unicode scalar rendering");
    return 0;
}
