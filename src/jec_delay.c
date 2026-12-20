/* Display pacing only. Do not consume input, turn time or random numbers. */
#include <time.h>
#ifdef _WIN32
extern void jec_win_sleep(int);
#endif

/* rg.c rebuilds saved games and verifies records without drawing frames. */
extern int rg_playing(void);

void
jec_delay_ms(int milliseconds)
{
    struct timespec interval;

    if (milliseconds <= 0 || rg_playing())
        return;

#ifdef _WIN32
    jec_win_sleep(milliseconds);
#else
    interval.tv_sec = milliseconds / 1000;
    interval.tv_nsec = (milliseconds % 1000) * 1000000L;
    /* An interrupted display wait may be shortened; do not postpone
     * the game's existing signal handling to finish an animation. */
    (void)nanosleep(&interval, (struct timespec *)0);
#endif
}
