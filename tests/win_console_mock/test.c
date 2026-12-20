#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "windows.h"
#include "tlhelp32.h"
#include "curses.h"
#include "jec_win_console.h"
static WINDOW mainwin, aux, blank, physical_cache;
WINDOW *stdscr = &mainwin;
WINDOW *curscr = &physical_cache;
int LINES=40,COLS=120;
static DWORD mode=5, clients=1;
static int console=1,pipe,visible=1,ended,calls,fail,resize_calls,proc_index;
static int rows=40, cols=120, curses_visible=1;
static int viewport_y, viewport_x, pos_calls;
static int absolute_vt_calls;
static COORD physical;
static int shell_parent, input_redirected, snapshot_failed;
static int unknown_parent, attached_shell, missing_client, sleeps, handoff_delay;
static int console_appears, conpty_resize, console_lookup_failed;
static DWORD client_ids[2]={7,9};
static char events[4096];
static void event(const char *x) { assert(strlen(events)+strlen(x)<sizeof events); strcat(events,x); }
static void reset(void) { events[0]=0; calls=pos_calls=absolute_vt_calls=0; }
HANDLE GetStdHandle(int i) { return (HANDLE)(intptr_t)(i+1); }
BOOL GetConsoleMode(HANDLE h,DWORD *m) { if (!console || (input_redirected && h == GetStdHandle(STD_INPUT_HANDLE))) return 0; *m=mode; return 1; }
BOOL SetConsoleMode(HANDLE h,DWORD m) { mode=m; return 1; }
DWORD GetFileType(HANDLE h) { return input_redirected && h==GetStdHandle(STD_INPUT_HANDLE) ? FILE_TYPE_PIPE : pipe?FILE_TYPE_PIPE:FILE_TYPE_CHAR; }
BOOL GetFileInformationByHandleEx(HANDLE h,int a,void *v,DWORD n) {
    FILE_NAME_INFO *f=v;
    if (pipe!=2) return 0;
    wcscpy(f->FileName,L"\\msys-123-pty0-to-master");
    f->FileNameLength=wcslen(f->FileName)*sizeof(wchar_t);
    return 1;
}
BOOL WriteFile(HANDLE h,const void *s,DWORD n,DWORD *written,void *o) {
    char buf[128]; int y,x;
    assert(n<sizeof buf); memcpy(buf,s,n); buf[n]=0; event(buf); *written=n;
    if (sscanf(buf,"\033[%d;%dH",&y,&x)==2) ++absolute_vt_calls;
    return 1;
}
DWORD GetCurrentProcessId(void) { return 7; }
DWORD GetConsoleProcessList(DWORD *p,DWORD n) {
    if (console_lookup_failed) return 0;
    p[0]=client_ids[0]; if (n>1) p[1]=client_ids[1]; return clients;
}
BOOL GetConsoleScreenBufferInfo(HANDLE h,CONSOLE_SCREEN_BUFFER_INFO *i) {
    if (!console) return 0;
    i->dwSize.X=viewport_x+cols; i->dwSize.Y=viewport_y+rows;
    i->srWindow=(SMALL_RECT){viewport_x,viewport_y,viewport_x+cols-1,viewport_y+rows-1}; return 1;
}
BOOL SetConsoleCursorPosition(HANDLE h,COORD p) {
    ++pos_calls;
    physical=p; event("POS"); return 1;
}
COORD GetLargestConsoleWindowSize(HANDLE h) { return (COORD){200,100}; }
BOOL SetConsoleWindowInfo(HANDLE h,BOOL a,const SMALL_RECT *r) {
    ++resize_calls; cols=r->Right+1; rows=r->Bottom+1; return 1;
}
BOOL SetConsoleScreenBufferSize(HANDLE h,COORD c) { return 1; }
HWND GetConsoleWindow(void) { return (HWND)1; }
BOOL IsWindowVisible(HWND h) { return visible; }
void Sleep(DWORD n) {
    assert(n==50); ++sleeps;
    if (handoff_delay && sleeps>=handoff_delay) {
        console_lookup_failed=0; snapshot_failed=0;
        if(console_appears) console=1;
    }
    if (conpty_resize && strstr(events,"\033[8;24;80t")) {
        rows=24; cols=80;
    }
}
BOOL CloseHandle(HANDLE h) { return 1; }
int lstrcmpiW(const wchar_t *a,const wchar_t *b) { return wcscmp(a,b); }
HANDLE CreateToolhelp32Snapshot(DWORD x,DWORD y) { return snapshot_failed ? INVALID_HANDLE_VALUE : (HANDLE)1; }
BOOL Process32FirstW(HANDLE h,PROCESSENTRY32W *p) {
    proc_index=0; p->th32ProcessID=7; p->th32ParentProcessID=8; wcscpy(p->szExeFile,L"rogue.exe"); return 1;
}
BOOL Process32NextW(HANDLE h,PROCESSENTRY32W *p) {
    ++proc_index;
    if (proc_index==1) {
        p->th32ProcessID=8;
        wcscpy(p->szExeFile,shell_parent?L"pwsh.exe":unknown_parent?L"other.exe":L"explorer.exe");
        return 1;
    }
    if (proc_index==2 && !missing_client) {
        p->th32ProcessID=9;
        wcscpy(p->szExeFile,attached_shell?L"cmd.exe":L"OpenConsole.exe");
        return 1;
    }
    return 0;
}
int isendwin(void) { return ended; }
int endwin(void) { ended=1; mode=0; event("END"); return 0; }
int curs_set(int show) { curses_visible=show; calls++; event(show?"CUR1":"CUR0"); return 0; }
int wrefresh(WINDOW *w) {
    event(w==&blank?"BLANK":"REFRESH");
    if (fail) return ERR;
    ended=0; w->touched=w->cleared=0;
    if (!w->leave) {
        curscr->y=w->by+w->y; curscr->x=w->bx+w->x;
    }
    /* Curses alone owns physical positioning. Model its hidden-frame
       behavior and the requested cursor at the end of a visible refresh. */
    physical=(COORD){70,23};
    if (curses_visible) physical=(COORD){viewport_x+curscr->x,viewport_y+curscr->y};
    return 0;
}
int napms(int x) { assert(x==0); event("DRAIN"); return 0; }
void keypad(WINDOW *w,int k) { w->keypad=k; }
int resize_term(int r,int c) { assert(!r&&!c); LINES=rows; COLS=cols; event("RESIZE"); return 0; }
void jec_win_game_modes(void) { if (console) mode|=5; }
void jec_win_restore_modes(void) {}
void jec_win_restore_nonbmp(WINDOW *w, void (*send)(const char *),
                             const unsigned char *dirty,int count) {
    COORD saved=physical;
    assert(w && send && count==LINES);
    assert(dirty);
    event("UNICODE");
    physical=(COORD){65,0}; /* a repaint can move the cursor temporarily */
    physical=saved; /* DEC restore returns the actual position */
}
int main(void) {
    jec_win_console_begin();
    jec_win_cursor_visible(0);
    assert(jec_win_refresh(&mainwin,1)==0);
    assert(calls==1 && strstr(events,"CUR0") && !strstr(events,"\033[?25h"));
    reset();
    jec_win_refresh(&mainwin,1);
    assert(!calls && !strstr(events,"\033[?25h"));
    jec_win_cursor_visible(1);
    assert(calls==1 && strstr(events,"CUR1"));
    aux.by=3; aux.bx=44; aux.y=4; aux.x=18;
    reset(); jec_win_refresh(&aux,1);
    assert(strstr(events,"REFRESHDRAINUNICODE\033[?25h\033[0 q") && !calls);
    assert(physical.Y==7 && physical.X==62);
    assert(jec_win_input_window()==&aux && aux.keypad);
    assert(!pos_calls && !absolute_vt_calls);
    jec_win_refresh(&blank,0);
    assert(jec_win_input_window()==&aux);
    jec_win_forget_window(&aux);
    assert(jec_win_input_window()==&mainwin);
    /* Message, status and room frames use curses coordinates only.
       An unchanged input target needs no redraw and no terminal CUP. */
    mainwin.y=0; mainwin.x=24; reset();
    assert(jec_win_refresh(&mainwin,1)==0 && physical.Y==0 && physical.X==24);
    mainwin.x=36;
    assert(jec_win_refresh(&mainwin,1)==0 && physical.Y==0 && physical.X==36);
    mainwin.y=11; mainwin.x=31;
    assert(jec_win_refresh(&mainwin,1)==0 && physical.Y==11 && physical.X==31);
    reset(); assert(jec_win_input_window()==&mainwin && !*events);
    mainwin.touched=1;
    reset(); assert(jec_win_input_window()==&mainwin);
    assert(strstr(events,"REFRESHDRAINUNICODE") && physical.X==31 && physical.Y==11);
    /* A moved logical prompt is refreshed before blocking, even without
       dirty cells. An unpositioned leaveok frame never causes a CUP. */
    mainwin.x=32;
    reset(); assert(jec_win_input_window()==&mainwin);
    assert(strstr(events,"REFRESH") && physical.X==32 && physical.Y==11);
    mainwin.x=31; mainwin.leave=1;
    reset(); jec_win_refresh(&mainwin,1);
    assert(!pos_calls && !absolute_vt_calls);
    mainwin.leave=0; jec_win_refresh(&mainwin,1);
    assert(physical.X==31 && physical.Y==11);
    jec_win_cursor_visible(0); reset();
    jec_win_refresh(&mainwin,1);
    assert(!strstr(events,"\033[?25h"));
    jec_win_cursor_visible(1);
    reset(); assert(jec_win_input_window()==&mainwin);
    assert(strstr(events,"REFRESH") && physical.X==31 && physical.Y==11);
    viewport_x=5; viewport_y=8;
    jec_win_refresh(&mainwin,1);
    assert(physical.X==36 && physical.Y==19);
    assert(!pos_calls && !absolute_vt_calls);
    viewport_x=viewport_y=0;
    endwin(); reset(); jec_win_console_end();
    assert(!mode && strstr(events,"\033[0m\033[0 q\033[?25h"));
    reset(); jec_win_console_begin(); jec_win_cursor_visible(0);
    fail=1; assert(jec_win_refresh(&mainwin,1)==ERR);
    fail=0; assert(jec_win_refresh(&mainwin,1)==0);
    assert(calls==1 && strstr(events,"CUR0") && !strstr(events,"\033[?25h"));
    endwin(); jec_win_console_end();
    /* Failed save returns directly to drawing: no explicit begin. */
    reset(); jec_win_cursor_visible(1); jec_win_refresh(&mainwin,1);
    assert(calls==1 && strstr(events,"CUR1") && strstr(events,"\033[0 q"));
    endwin(); reset(); jec_win_console_end();
    assert(strstr(events,"\033[0m\033[0 q\033[?25h"));
    mode=5; reset(); shell_parent=1;
    assert(!jec_win_is_direct_launch());
    assert(!jec_win_wait_direct_launch() && !sleeps);
    jec_win_resize_direct_launch(); jec_win_retry_direct_launch_resize();
    assert(!resize_calls && !strstr(events,"\033[8;"));
    shell_parent=0; clients=2; attached_shell=1;
    assert(!jec_win_is_direct_launch());
    assert(!jec_win_wait_direct_launch() && !sleeps);
    jec_win_resize_direct_launch(); jec_win_retry_direct_launch_resize();
    assert(!resize_calls && !strstr(events,"\033[8;"));
    attached_shell=0; unknown_parent=1;
    assert(!jec_win_wait_direct_launch() && !sleeps);
    jec_win_resize_direct_launch(); jec_win_retry_direct_launch_resize();
    assert(!resize_calls && !strstr(events,"\033[8;"));
    unknown_parent=0;
    /* Recognized direct launcher, no attached shell. A shared ConPTY may
       resize by VT only, never the Win32 buffer API. */
    assert(jec_win_is_direct_launch());
    conpty_resize=1;
    mode=0; /* VT not yet enabled */
    jec_win_resize_direct_launch(); jec_win_retry_direct_launch_resize();
    assert(!resize_calls && rows==24 && cols==80 && LINES==24 && COLS==80);
    assert(strstr(events,"\033[8;24;80t") && strstr(events,"RESIZE"));
    conpty_resize=0; reset();
    /* Unresolved client or overflow must not be treated as no shell. */
    missing_client=1; sleeps=0;
    assert(!jec_win_wait_direct_launch() && sleeps==7);
    missing_client=0; clients=65; sleeps=0;
    assert(!jec_win_wait_direct_launch() && sleeps==7);
    clients=1;
    assert(jec_win_is_direct_launch());
    input_redirected=1; sleeps=0;
    assert(!jec_win_wait_direct_launch() && !sleeps);
    jec_win_resize_direct_launch();
    assert(!resize_calls);
    input_redirected=0;
    /* During handoff: no process list, snapshot failure, or console yet. */
    snapshot_failed=1; console_lookup_failed=1; sleeps=0; handoff_delay=3;
    assert(jec_win_wait_direct_launch() && sleeps==3);
    console=0; console_appears=1; sleeps=0;
    assert(jec_win_wait_direct_launch() && sleeps==3);
    console_appears=0; handoff_delay=0;
    snapshot_failed=1; sleeps=0;
    assert(!jec_win_wait_direct_launch() && sleeps==7);
    snapshot_failed=0;
    unknown_parent=1; assert(jec_win_is_direct_launch()); unknown_parent=0;
    rows=40; cols=120; LINES=40; COLS=120;
    console_lookup_failed=1; sleeps=0; handoff_delay=3;
    jec_win_resize_direct_launch(); assert(!resize_calls);
    jec_win_retry_direct_launch_resize(); assert(sleeps==3);
    handoff_delay=0;
    assert(resize_calls && rows==24 && cols==80 && LINES==24 && COLS==80 && strstr(events,"RESIZE"));
    reset(); console=0; pipe=0; assert(!jec_win_vt_ready() && !jec_win_is_direct_launch());
    setenv("TERM","xterm-256color",1); pipe=1; assert(!jec_win_vt_ready());
    pipe=2; assert(jec_win_vt_ready());
    reset(); mainwin.y=4; mainwin.x=7; jec_win_refresh(&mainwin,1);
    assert(!pos_calls && !absolute_vt_calls && strstr(events,"\033[?25h"));
    pipe=1; reset(); jec_win_refresh(&mainwin,1);
    assert(!pos_calls && !strstr(events,"\033["));
    puts("PASS: curses-owned cursor, no direct position escapes, message/status/overlay redraw, input target, hidden cursor, resume, resize and redirection");
    return 0;
}
