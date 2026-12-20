#ifndef JEC_WIN_LAUNCH_H
#define JEC_WIN_LAUNCH_H
#ifdef _WIN32
#include <stddef.h>
/* Keep this explicit argument out of the game input/save record. */
#define JEC_WIN_NEW_ARG "--new"
#define JEC_WIN_NEW_ARG_W L"--new"
/* Private arguments/status used only between the replay supervisor and game. */
#define JEC_WIN_REPLAY_ARG "--replay-child"
#define JEC_WIN_REPLAY_ARG_W L"--replay-child"
#define JEC_WIN_REPLAY_DIRECT_ARG "--replay-child-direct"
#define JEC_WIN_REPLAY_DIRECT_ARG_W L"--replay-child-direct"
#define JEC_WIN_REPLAY_AGAIN 73
void jec_win_replay_set_child(int);
int jec_win_replay_child_direct(void);
int jec_win_replay(void);
enum jec_win_launch_choice {
    JEC_WIN_LAUNCH_NEW, JEC_WIN_LAUNCH_DEFAULT,
    JEC_WIN_LAUNCH_OTHER, JEC_WIN_LAUNCH_QUIT, JEC_WIN_LAUNCH_ERROR
};
int jec_win_launch_save(int, const char *, char *, size_t);
void jec_win_pause_error(void);
void jec_win_pause_record_error(int);
#endif
#endif
