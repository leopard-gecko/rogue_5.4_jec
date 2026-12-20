#include <errno.h>
/*
 * Various installation dependent routines
 *
 * @(#)mach_dep.c	X.XX (Berkeley) XX/XX/XX
 */

/*
 * The various tuneable defines are:
 *
 *	SCOREFILE	Where/if the score file should live.
 *	ALLSCORES	Score file is top ten scores, not top ten
 *			players.  This is only useful when only a few
 *			people will be playing; otherwise the score file
 *			gets hogged by just a few people.
 *	NUMSCORES	Number of scores in the score file (default 10).
 *	NUMNAME		String version of NUMSCORES (first character
 *			should be capitalized) (default "Ten").
 *	MAXLOAD		What (if any) the maximum load average should be
 *			when people are playing.
 *		LOADAV		Should it use it's own routine to get
 *				the load average?
 *		NAMELIST	If so, where does the system namelist
 *				hide?
 *	MAXUSERS	What (if any) the maximum user count should be
 *			when people are playing.  If defined, then
 *		UCOUNT		Should it use it's own routine to count
 *				users?
 *		UTMP		If so, where does the user list hide?
 *	CHECKTIME	How often/if it should check during the game
 *			for high load average.
 *	WARNTIME	How much time between warnings when load gets
 *			too high (if not defined, it is the same as
 *			CHECKTIME).
 */

#include <curses.h>
#include "mach_dep.h"
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifndef _WIN32
#include <sys/file.h>
#endif
#include <fcntl.h>

#ifdef SCOREFILE

static char *Lockfile = "/tmp/.fredlock";

#endif

#ifndef NUMSCORES
#define NUMSCORES	10
#define NUMNAME		"Ten"
#endif

unsigned int Numscores = NUMSCORES;
char *Numname = NUMNAME;

#ifdef ALLSCORES
bool Allscore = TRUE;
#else
bool Allscore = FALSE;
#endif

#ifdef CHECKTIME
static int Num_checks;		/* times we've gone over in checkout() */

#ifndef WARNTIME
#define	WARNTIME CHECKTIME
#endif
#endif
int (*tstp_handler)();		/* what a stop is to do while the game is on the screen */

/*
 * init_check:
 *	Check out too see if it is proper to play the game now
 */
init_check()
{
#if defined(MAXLOAD) || defined(MAXUSERS)
    if (too_much())
    {
	printf("Sorry, %s, but the system is too loaded now.\n", Whoami);
	printf("Try again later.  Meanwhile, why not enjoy a%s %s?\n",
	    vowelstr(Fruit), Fruit);
	if (author())
	    printf("However, since you're a good guy, it's up to you\n");
	else
	    exit(1);
    }
#endif
}

/*
 * open_score:
 *	Open up the score file for future use, and then
 *	setuid(getuid()) in case we are running setuid.
 */
open_score()
{
    register int i;
#ifdef SCOREFILE
    struct stat sbuf, sbuf2;
#endif

#ifdef _WIN32
    Fd = open(SCOREFILE, O_RDWR | O_CREAT, 0600);
#else
    while ((i = open("/dev/null", O_RDWR)) >= 0 && i < 3)
	continue;
    if (i >= 3)
	close(i);
#ifdef SCOREFILE
#ifdef JEC_BUILD
    if (lstat(SCOREFILE, &sbuf) < 0 && errno == ENOENT)
    {
        i = open(SCOREFILE, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
        if (i >= 0)
            close(i);
        else if (errno != EEXIST)
            perror(SCOREFILE);
    }
#endif
    if (lstat(SCOREFILE, &sbuf) < 0 || (sbuf.st_mode & S_IFMT) != S_IFREG)
	Fd = -1;
    else if (sbuf.st_nlink != 1)
    {
	fprintf(stderr, "rogue: %s has more than one name; no scores are kept\n",
	    SCOREFILE);
	Fd = -1;
    }
    else if ((Fd = open(SCOREFILE, O_RDWR|O_NONBLOCK|O_NOFOLLOW)) >= 0
	&& (Fd < 3 || fstat(Fd, &sbuf2) < 0
	|| sbuf2.st_dev != sbuf.st_dev || sbuf2.st_ino != sbuf.st_ino))
    {
	close(Fd);
	Fd = -1;
    }
#else
    Fd = -1;
#endif
    if ((setregid(getgid(), getgid()) < 0 || setreuid(getuid(), getuid()) < 0)
	&& (getegid() != getgid() || geteuid() != getuid()))
    {
	perror("rogue");
	exit(1);
    }
    setuid(getuid());
    setgid(getgid());
#endif
}

/*
 * setup:
 *	Get starting setup for all games
 */
setup()
{
    int auto_save(), quit(), endit(), tstp();
#ifdef CHECKTIME
    int checkout();
    sigset_t set;
#endif

    sprintf(Prbuf, "%d", LINES);
    setenv("LINES", Prbuf, 1);
    sprintf(Prbuf, "%d", COLS);
    setenv("COLUMNS", Prbuf, 1);

#ifndef _WIN32
    signal(SIGHUP, SIG_IGN);	/* the end of the input ends the game */
#endif
#ifndef DUMP
    signal(SIGILL, auto_save);
#ifndef _WIN32
    signal(SIGTRAP, auto_save);
    signal(SIGIOT, auto_save);
#endif
#ifdef SIGEMT
    signal(SIGEMT, auto_save);
#endif
    signal(SIGFPE, auto_save);
#ifndef _WIN32
    signal(SIGBUS, auto_save);
    signal(SIGSEGV, auto_save);
    signal(SIGSYS, auto_save);
#endif
    signal(SIGTERM, auto_save);
#endif

#ifdef notdef
    signal(SIGINT, quit);
#else
    signal(SIGINT, SIG_IGN);
#endif
#ifndef DUMP
#ifndef _WIN32
    signal(SIGQUIT, endit);
#endif
#endif
#ifdef SIGXFSZ
    signal(SIGXFSZ, SIG_IGN);
#endif
#ifdef CHECKTIME
    signal(SIGALRM, checkout);
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    sigprocmask(SIG_UNBLOCK, &set, (sigset_t *) NULL);
    alarm(CHECKTIME * 60);
    Num_checks = 0;
#endif
#ifdef SIGTSTP
    tstp_handler = signal(SIGTSTP, SIG_IGN);
    signal(SIGTSTP, tstp_handler);
#endif
    crmode();				/* Cbreak mode */
    noecho();				/* Echo off */
    nonl();
#ifdef _WIN32
    keypad(stdscr, TRUE);
#endif
#ifdef TIOCGLTC
    getltchars();			/* get the local tty chars */
#endif
}

/*
 * getltchars:
 *	Get the local tty chars for later use
 */
getltchars()
{
#ifdef TIOCGLTC
    ioctl(1, TIOCGLTC, &Ltc);
    Got_ltc = TRUE;
    Orig_dsusp = Ltc.t_dsuspc;
    if (Orig_dsusp == CTRL('Y'))
    {
	Ltc.t_dsuspc = Ltc.t_suspc;
	ioctl(1, TIOCSLTC, &Ltc);
    }
#endif
}

/*
 * start_score:
 *	Start the scoring sequence
 */
start_score()
{
#ifdef CHECKTIME
    signal(SIGALRM, SIG_IGN);
#endif
}

/*
 * is_symlink:
 *	See if the file has a symbolic link
 */
is_symlink(sp)
char *sp;
{
#ifdef S_IFLNK
    struct stat sbuf2;

    if (lstat(sp, &sbuf2) < 0)
	return FALSE;
    else
	return ((sbuf2.st_mode & S_IFMT) != S_IFREG);
#else
    return FALSE;
#endif
}

#if defined(MAXLOAD) || defined(MAXUSERS)
/*
 * too_much:
 *	See if the system is being used too much for this game
 */
too_much()
{
#ifdef MAXLOAD
    double avec[3];
#endif
#ifdef MAXUSERS
    register int cnt;
#endif

#ifdef MAXLOAD
    loadav(avec);
    if (avec[1] > MAXLOAD)
	return TRUE;
#endif
#ifdef MAXUSERS
    if (ucount() > MAXUSERS)
	return TRUE;
#endif
    return FALSE;
}

/*
 * author:
 *	See if a user is an author of the program
 */
author()
{
#ifdef MASTER
    if (Wizard)
	return TRUE;
#endif
    switch (getuid())
    {
	case -1:
	    return TRUE;
	default:
	    return FALSE;
    }
}
#endif

#ifdef CHECKTIME
/*
 * checkout:
 *	Check each CHECKTIME seconds to see if the load is too high
 */
checkout()
{
    int checktime;
    sigset_t set;
    static char *msgs[] = {
	"The load is too high to be playing.  Please leave in %.2f minutes",
	"Please save your game.  You have %.2f minutes",
	"Last warning.  You have %.2f minutes to leave",
    };

    signal(SIGALRM, checkout);
    sigemptyset(&set);
    sigaddset(&set, SIGALRM);
    sigprocmask(SIG_UNBLOCK, &set, (sigset_t *) NULL);
    if (too_much())
    {
	if (author())
	{
	    Num_checks = 1;
	    chmsg("The load is rather high, O exaulted one");
	}
	else if (Num_checks++ == 3)
	    fatal("Sorry.  You took too long.  You are dead\n");
	checktime = (WARNTIME * 60) / Num_checks;
	alarm(checktime);
	chmsg(msgs[Num_checks - 1], ((double) checktime / 60.0));
    }
    else
    {
	if (Num_checks)
	{
	    Num_checks = 0;
	    chmsg("The load has dropped back down.  You have a reprieve");
	}
	alarm(CHECKTIME * 60);
    }
}

/*
 * chmsg:
 *	checkout()'s version of msg.  If we are in the middle of a
 *	shell, do a printf instead of a msg to avoid the refresh.
 */
/* VARARGS1 */
chmsg(fmt, arg)
char *fmt;
double arg;
{
    if (!In_shell)
	msg(fmt, arg);
    else
    {
	printf(fmt, arg);
	putchar('\n');
	fflush(stdout);
    }
}
#endif

#ifdef LOADAV
/*
 * loadav:
 *	Looking up load average in core (for system where the loadav()
 *	system call isn't defined
 *	On a POSIX system, ask getloadavg() for it
 */

#ifndef _POSIX_VERSION
#include <nlist.h>

struct nlist avenrun = {
    "_avenrun"
};

#ifndef	NAMELIST
#define	NAMELIST "/vmunix"
#endif
#endif

loadav(avg)
register double *avg;
{
#ifdef _POSIX_VERSION
    int getloadavg();

    if (getloadavg(avg, 3) < 3)
	avg[0] = avg[1] = avg[2] = 0.0;
#else
    register int kmem;

    if ((kmem = open("/dev/kmem", 0)) < 0)
	goto bad;
    nlist(NAMELIST, &avenrun);
    if (avenrun.n_type == 0)
    {
	close(kmem);
bad:
	avg[0] = 0.0;
	avg[1] = 0.0;
	avg[2] = 0.0;
	return;
    }

    lseek(kmem, (long) avenrun.n_value, 0);
    read(kmem, (char *) avg, 3 * sizeof (double));
    close(kmem);
#endif
}
#endif

#ifdef UCOUNT
/*
 * ucount:
 *	Count number of users on the system
 *	On a POSIX system, count the logins that getutxent() gives
 */
#if defined(__OpenBSD__)
#elif defined(_POSIX_VERSION)
#include <utmpx.h>
#else
#include <utmp.h>

struct utmp buf;
#endif

ucount()
{
#if defined(__OpenBSD__)
    return 0;			/* it has no getutxent() to ask */
#elif defined(_POSIX_VERSION)
    register struct utmpx *up;
    register int count;

    count = 0;
    setutxent();
    while ((up = getutxent()) != NULL)
	if (up->ut_type == USER_PROCESS)
	    count++;
    endutxent();
    return count;
#else
    register struct utmp *up;
    register FILE *utmp;
    register int count;

    if ((utmp = fopen(UTMP, "r")) == NULL)
	return 0;

    up = &buf;
    count = 0;

    while (fread(up, 1, sizeof (*up), utmp) > 0)
	if (buf.ut_name[0] != '\0')
	    count++;
    fclose(utmp);
    return count;
#endif
}
#endif

/*
 * lock_sc:
 *	lock the score file.  If it takes too long, ask the user if
 *	they care to wait.  Return TRUE if the lock is successful.
 */
lock_sc()
{
#ifdef _WIN32
    return jec_win_lock(Fd);
#else
#ifdef SCOREFILE
#ifdef LOCK_EX
	return (flock(Fd, LOCK_EX) >= 0);
#else
    register int cnt;
    static struct stat sbuf;
    time_t time();

over:
    close(8);	/* just in case there are no files left */
    if (creat(Lockfile, 0000) >= 0)
	return TRUE;
    for (cnt = 0; cnt < 5; cnt++)
    {
	sleep(1);
	if (creat(Lockfile, 0000) >= 0)
	    return TRUE;
    }
    if (stat(Lockfile, &sbuf) < 0)
    {
	creat(Lockfile, 0000);
	return TRUE;
    }
    if (time(NULL) - sbuf.st_mtime > 10)
    {
	if (unlink(Lockfile) < 0)
	    return FALSE;
	goto over;
    }
    else
    {
	printf(JSTR("スコアファイルが使用中です。\n", "The score file is very busy.  Do you want to wait longer\n"));
	printf(JSTR("記録できるようになるまで待ちますか？\n", "for it to become free so your score can get posted?\n"));
	printf(JSTR("待つなら y を押してください。\n", "If so, type \"y\"\n"));
	fgets(Prbuf, MAXSTR, stdin);
	if (Prbuf[0] == 'y')
	    for (;;)
	    {
		if (creat(Lockfile, 0000) >= 0)
		    return TRUE;
		if (stat(Lockfile, &sbuf) < 0)
		{
		    creat(Lockfile, 0000);
		    return TRUE;
		}
		if (time(NULL) - sbuf.st_mtime > 10)
		{
		    if (unlink(Lockfile) < 0)
			return FALSE;
		}
		sleep(1);
	    }
	else
	    return FALSE;
    }
#endif
#endif
#endif
}

/*
 * unlock_sc:
 *	Unlock the score file
 */
unlock_sc()
{
#ifdef _WIN32
    jec_win_unlock(Fd);
#else
#ifdef SCOREFILE
#ifdef LOCK_EX
    flock(Fd, LOCK_UN);
#else
    unlink(Lockfile);
#endif
#endif
#endif
}
