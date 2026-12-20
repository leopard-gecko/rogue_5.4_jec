#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "windows.h"
#include "curses.h"
#include "jec_win_console.h"

void jec_win_init(void);
static UINT cp=932,outcp=437;
static DWORD inmode=0x77,outmode=0x12;
static int attached, writes, env_writes;
HANDLE GetStdHandle(int i) { return (HANDLE)(intptr_t)(i+1); }
BOOL GetConsoleMode(HANDLE h,DWORD *mode) {
    if (!attached) return 0;
    *mode=h==GetStdHandle(STD_INPUT_HANDLE)?inmode:outmode;
    return 1;
}
BOOL SetConsoleMode(HANDLE h,DWORD mode) {
    assert(attached); ++writes;
    if (h==GetStdHandle(STD_INPUT_HANDLE)) inmode=mode;
    else outmode=mode;
    return 1;
}
UINT GetConsoleCP(void) { return attached?cp:0; }
UINT GetConsoleOutputCP(void) { return attached?outcp:0; }
BOOL SetConsoleCP(UINT value) { assert(attached); ++writes; cp=value; return 1; }
BOOL SetConsoleOutputCP(UINT value) { assert(attached); ++writes; outcp=value; return 1; }
int _putenv_s(const char *name,const char *value) { ++env_writes; return setenv(name,value,1); }
int main(int argc,char **argv)
{
    attached=argc>1 && !strcmp(argv[1],"direct");
    setenv("PDC_VT","ALT",1);
    jec_win_init();
    assert(env_writes==1 && !strcmp(getenv("PDC_VT"),"ALT RGB"));
    if (!attached && argc>1 && !strcmp(argv[1],"after-curses")) {
        assert(!writes);
        jec_win_before_curses(); assert(!writes);
        attached=1; /* Too late to know pre-curses defaults. */
        inmode=0; outmode=5; cp=CP_UTF8; outcp=CP_UTF8;
        jec_win_game_modes(); assert(!writes);
        /* PDCurses restored the actual original values. */
        inmode=0x77; outmode=0x12; cp=932; outcp=437;
        jec_win_restore_modes(); assert(!writes);
        assert(cp==932 && outcp==437 && outmode==0x12 && inmode==0x77);
        puts("PASS: no false original-mode snapshot after curses");
        return 0;
    }
    if (!attached) {
        assert(!writes);
        jec_win_restore_modes(); assert(!writes);
        attached=1; /* Late Windows Terminal handoff. */
        jec_win_game_modes();
    }
    assert(cp==CP_UTF8 && outcp==CP_UTF8 && outmode==0x17 && inmode==0x77);
    jec_win_before_curses();
    /* A curses/shell call changed mode and code pages; game modes are
       reapplied but the originally captured settings must survive. */
    inmode=0; outmode=0; cp=1252; outcp=1252;
    jec_win_game_modes();
    assert(cp==CP_UTF8 && outcp==CP_UTF8 && outmode==5 && !inmode);
    jec_win_init(); assert(env_writes==1); /* no duplicate RGB flag */
    jec_win_restore_modes();
    assert(cp==932 && outcp==437 && outmode==0x12 && inmode==0x77);
    jec_win_game_modes();
    jec_win_restore_modes();
    assert(cp==932 && outcp==437 && outmode==0x12 && inmode==0x77);
    puts("PASS: console state capture, late attachment, UTF-8/VT reapply, original-mode restore and palette flag");
    return 0;
}
