#ifndef JEC_WIN_CONSOLE_H
#define JEC_WIN_CONSOLE_H
#ifdef _WIN32
/* curses.h must precede this header; no Win32 types in game sources. */
void jec_win_console_begin(void);
void jec_win_console_end(void);
void jec_win_cursor_visible(int);
int jec_win_refresh(WINDOW *, int);
WINDOW *jec_win_input_window(void);
void jec_win_forget_window(WINDOW *);
int jec_win_is_direct_launch(void);
int jec_win_wait_direct_launch(void);
void jec_win_resize_direct_launch(void);
void jec_win_retry_direct_launch_resize(void);
int jec_win_vt_ready(void);
void jec_win_game_modes(void);
void jec_win_before_curses(void);
void jec_win_restore_modes(void);
#endif
#endif
