#ifndef WIN_REPLAY_MOCK_PROCESS_H
#define WIN_REPLAY_MOCK_PROCESS_H
#include <stdint.h>
#include <wchar.h>
#define _P_WAIT 0
intptr_t _wspawnv(int, const wchar_t *, const wchar_t *const *);
#endif
