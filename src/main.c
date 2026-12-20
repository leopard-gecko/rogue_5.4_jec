/*
 * Exploring the dungeons of doom
 * Copyright (C) 1981 by Michael Toy, Ken Arnold, and Glenn Wichman
 * All rights reserved
 *
 * @(#)main.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <signal.h>
#include <errno.h>
#ifndef _WIN32
#include <sys/wait.h>
#include <pwd.h>
#endif
#include <term.h>
#include "rogue.h"
#include "jec_win_console.h"
#include "jec_win_launch.h"

/*
 * main:
 *	The main program, of course
 */
main(argc, argv, envp)
int argc;
char **argv;
char **envp;
{
    register char *env;
#ifndef _WIN32
    register struct passwd *pw;
#endif
    register int lowtime;
    static char *opts;
#ifdef _WIN32
    int original_argc, launch_choice;
    char selected_save[MAXSTR];
#endif
    int quit();
    char *getpass(), *crypt();

    /*
     * Open the score file and give up any set-id privileges first,
     * before anything is read from the environment or the terminal (Unix).
     */
#ifdef JEC_BUILD
#ifdef _WIN32
    jec_win_init();
    argv = jec_win_argv(&argc);
    if (!argv) { fputs("Cannot read Unicode command line.\n", stderr); jec_error_exit(1); }
    original_argc = argc;
    if (argc == 2 && (!strcmp(argv[1], JEC_WIN_REPLAY_ARG) ||
                      !strcmp(argv[1], JEC_WIN_REPLAY_DIRECT_ARG))) {
        jec_win_replay_set_child(!strcmp(argv[1], JEC_WIN_REPLAY_DIRECT_ARG));
        argc = 1;    /* Fresh game, supervised by the original process. */
    } else if (argc == 2 && !strcmp(argv[1], JEC_WIN_NEW_ARG))
        argc = 1;    /* Explicit fresh game. */
    opts = jec_win_env("ROGUEOPTS");
#else
    opts = getenv("ROGUEOPTS");
    if (geteuid() != getuid() || getegid() != getgid())
    {
        fprintf(stderr, "Set-ID execution is unsupported.\n");
        return 1;
    }
#endif
    if (sizeof(JEC_SAVE) > MAXSTR)
    {
        fprintf(stderr, "Save path exceeds %d bytes.\n", MAXSTR - 1);
        jec_error_exit(1);
    }
#endif
    jec_init_language(opts);
#ifndef _WIN32
    open_score();
#endif

#ifndef DUMP
#ifndef _WIN32
    signal(SIGQUIT, exit);
#endif
    signal(SIGILL, exit);
#ifndef _WIN32
    signal(SIGTRAP, exit);
    signal(SIGIOT, exit);
#endif
#ifdef SIGEMT
    signal(SIGEMT, exit);
#endif
    signal(SIGFPE, exit);
#ifndef _WIN32
    signal(SIGBUS, exit);
    signal(SIGSEGV, exit);
    signal(SIGSYS, exit);
#endif
#endif

    /* Keep the executable name before wizard authentication consumes argv[1]. */
    Progname = *argv;

#ifdef MASTER
    /*
     * Check to see if he is a wizard
     */
    if (argc >= 2 && argv[1][0] == '\0')
	if ((env = getpass(JSTR("魔法使いの合言葉は？ ", "Wizard's password: "))) != NULL
	    && (env = crypt(env, "mT")) != NULL
	    && strcmp(PASSWD, env) == 0)
	{
	    Wizard = TRUE;
	    Player.t_flags |= SEEMONST;
	    argv++;
	    argc--;
	}
#endif

    /*
     * get Home and options from environment
     */
#ifdef _WIN32
    env = jec_win_env("USERPROFILE");
    if (env) {
        strncpy(Home, env, MAXSTR);
        free(env);
    }
#else
    if ((env = getenv("HOME")) != NULL)
	strncpy(Home, env, MAXSTR);
    else if ((pw = getpwuid(getuid())) != NULL)
	strncpy(Home, pw->pw_dir, MAXSTR);
#endif
    /*
     * A home directory too long to hold with its slash is taken as none:
     * cut short, it would name another
     */
    if (Home[MAXSTR - 2] != '\0')
	Home[0] = '\0';
    else
	strcat(Home, "/");

#ifdef JEC_BUILD
    strcpy(File_name, JEC_SAVE);
#else
    if (strlen(Home) + strlen("rogue.save") < MAXSTR)
	strcpy(File_name, Home);
    else
	File_name[0] = '\0';
    strcat(File_name, "rogue.save");
#endif

    if ((env = opts) != NULL)
	parse_opts(env);
    if (jec_score_path(File_name)) {
        fputs(JSTR("スコアファイルをセーブ先に指定できません。\n",
                   "The score file cannot be used as a save file.\n"), stderr);
        jec_error_exit(1);
    }
    jec_remember_startup_save();
#ifdef _WIN32
    if (!Whoami[0]) {
        const char *name = jec_win_username();
        strucpy(Whoami, (char *)name, (int)strlen(name));
    }
#else
    if (env == NULL || Whoami[0] == '\0')
	if ((pw = getpwuid(getuid())) == NULL)
	{
	    printf(JSTR("いったい、あなたは誰ですか？\n", "Say, who the hell are you?\n"));
	    exit(1);
	}
	else
	    strucpy(Whoami, pw->pw_name, strlen(pw->pw_name));

#endif
#ifdef _WIN32
    free(opts); opts = NULL;
    /* The menu is before curses and before the score file is opened:
       choosing Quit leaves data files untouched. */
    launch_choice = jec_win_launch_save(original_argc, File_name,
                                         selected_save, sizeof selected_save);
    if (launch_choice == JEC_WIN_LAUNCH_QUIT)
        return 0;
    if (launch_choice == JEC_WIN_LAUNCH_ERROR)
        jec_error_exit(1);
#endif
    lowtime = (int) time(NULL);
    env = getenv("SEED");

    if (env)
	Seed = atoi(env);
    else
	Seed = 0;

    if (Seed > 0)
	Dnum = Seed;
    else
	Dnum = lowtime + getpid();
    Seed = Dnum;

    /*
     * check for print-score option
     */
    if (argc == 2)
	if (strcmp(argv[1], "-s") == 0)
	{
#ifdef _WIN32
            open_score();
            if (Fd < 0) {
                fputs(JSTR("スコアファイルを開けません。\n",
                           "Cannot open the score file.\n"), stderr);
                jec_error_exit(1);
            }
#endif
	    Noscore = TRUE;
	    score(0, -1, 0);
	    exit(0);
	}
	else if (strcmp(argv[1], "-d") == 0)
	{
#ifdef _WIN32
            open_score();
#endif
	    Dnum = rnd(100);	/* throw away some rnd()s to break patterns */
	    while (--Dnum > 0)
		rnd(100);
	    Purse = rnd(100) + 1;
	    Level = rnd(100) + 1;
#ifdef _WIN32
            jec_win_resize_direct_launch();
            jec_win_before_curses();
#endif
            if (!initscr()) {
                fputs(JSTR("画面を初期化できません。\n",
                           "Cannot initialize the screen.\n"), stderr);
                jec_error_exit(1);
            }
	    jec_screen_signals();
#ifdef _WIN32
            jec_win_retry_direct_launch_resize();
#endif
	    getmaxyx(stdscr, LINES, COLS);
	    if (LINES > NUMLINES)	/* cap the game at 24 lines */
		LINES = NUMLINES;
	    if (COLS > NUMCOLS)			/* of 80 columns */
		COLS = NUMCOLS;
	    crmode();
#ifdef _WIN32
            if (LINES < NUMLINES || COLS < NUMCOLS) {
                jec_endwin();
                fprintf(stderr, JSTR("画面は最低80列×24行必要です。\n",
                                     "The screen must be at least 80x24.\n"));
                jec_error_exit(1);
            }
            noecho(); keypad(stdscr, TRUE);
#endif
	    getltchars();
	    jec_colors();
	    death(death_monst());
	    exit(0);
	}

    init_check();			/* check for legal startup */
#ifdef _WIN32
    if (argc > 2) {
        fputs(JSTR("起動時の引数が多すぎます。セーブパスは引用符で囲んでください。\n",
                   "Too many arguments. Quote a save path that contains spaces.\n"), stderr);
        jec_error_exit(1);
    }
    if (launch_choice == JEC_WIN_LAUNCH_DEFAULT ||
        launch_choice == JEC_WIN_LAUNCH_OTHER)
    {
        if (!restore(launch_choice == JEC_WIN_LAUNCH_DEFAULT ?
                     "-r" : selected_save, envp))
            my_exit(1);
    }
    else
#endif
    if (argc == 2)
	if (!restore(argv[1], envp))	/* Note: restore will now return */
	    my_exit(1);
#ifdef _WIN32
    /* Do not create a scoreboard on an invalid startup save or while
       verifying a finished record. The game will open it before play. */
    if (!rg_checking()) open_score();
#endif
#ifdef MASTER
    if (Wizard || env)
#else
    if (env)
#endif
	printf(JSTR("やあ、%s。#%dのダンジョンへようこそ・・・", "Hello %s, welcome to dungeon #%d"), Whoami, Dnum);
    else
	printf(JSTR("やあ、%s。 ダンジョンを掘っている間、ちょっと待っててね...", "Hello %s, just a moment while I dig the dungeon..."), Whoami);
    if (fflush(stdout) == 0)
	jec_delay_ms(1000);	/* Visible greeting; skipped during replay. */

#ifdef _WIN32
    if (!rg_checking()) jec_win_resize_direct_launch();
    jec_win_before_curses();
#endif
    if (!initscr()) {
        fputs(JSTR("画面を初期化できません。\n",
                   "Cannot initialize the screen.\n"), stderr);
        jec_error_exit(1);
    }
    jec_screen_signals();
#ifdef _WIN32
    if (!rg_checking()) jec_win_retry_direct_launch_resize();
#endif
    getmaxyx(stdscr, LINES, COLS);
    if (LINES > NUMLINES)		/* cap the game at 24 lines */
	LINES = NUMLINES;
    if (COLS > NUMCOLS)			/* of 80 columns */
	COLS = NUMCOLS;
    init_probs();			/* Set up prob tables for objects */
    init_player();			/* Set up initial Player stats */
    init_names();			/* Set up names of scrolls */
    init_colors();			/* Set up colors of potions */
    init_stones();			/* Set up stone settings of rings */
    init_materials();			/* Set up materials of wands */
    setup();

    /*
     * The screen must be at least NUMLINES x NUMCOLS
     */
    if (LINES < NUMLINES || COLS < NUMCOLS)
    {
	jec_endwin();
	fprintf(stderr, JSTR("ごめん！ 画面の大きさは最低 %dx%d なんだ。\n", "Sorry, the screen must be at least %dx%d\n"), NUMLINES, NUMCOLS);
	my_exit(1);
    }

    /*
     * Set up windows
     */
    Hw = newwin(LINES, COLS, 0, 0);
    if (!Hw) {
        jec_endwin();
        fputs(JSTR("画面を作成できません。\n", "Cannot create the game window.\n"), stderr);
        jec_error_exit(1);
    }
#ifdef MASTER
    Noscore = Wizard;
#endif
    jec_colors();
    new_level();			/* Draw current level */
    /*
     * Start up daemons and fuses
     */
    start_daemon(runners, 0, AFTER);
    start_daemon(doctor, 0, AFTER);
    start_daemon(stomach, 0, AFTER);
    fuse(swander, 0, WANDERTIME, AFTER);
    playit();
}

/*
 * endit:
 *	Exit the program abnormally.
 */
endit(sig)
int sig;
{
    fatal(JSTR("それでは、またね。", "Okay, bye bye!"));
}

/*
 * fatal:
 *	Exit the program, printing a message.
 */
fatal(s)
char *s;
{
    mvcur(0, COLS - 1, LINES - 1, 0);
#ifdef _WIN32
    clrtoeol(); refresh(); jec_endwin();
#else
    if (tigetstr("el") != NULL)
    {
	putp(tigetstr("el"));
	jec_endwin();
    }
    else
    {
	jec_endwin();
	putchar('\n');
    }
#endif
    printf("%s\n", s);
    my_exit(0);
}

/*
 * rnd:
 *	Pick a very random number.
 */
unsigned
rnd(range)
register unsigned range;
{
    return range == 0 ? 0 : RN % range;
}

/*
 * roll:
 *	Roll a number of dice
 */
roll(number, sides)
register int number, sides;
{
    register int dtotal = 0;

    while (number--)
	dtotal += rnd(sides)+1;
    return dtotal;
}

#ifdef SIGTSTP
/*
 * tstp:
 *	Handle stop and start signals
 */
tstp(ignored)
int ignored;
{
    /*
     * leave nicely
     */
    mvcur(0, COLS - 1, LINES - 1, 0);
    jec_endwin();
    fflush(stdout);
#ifdef TIOCGLTC
    if (Got_ltc && Orig_dsusp == ('Y' & 037))
    {
	Ltc.t_dsuspc = Orig_dsusp;
	ioctl(0, TIOCSLTC, &Ltc);
    }
#endif
    kill(0, SIGSTOP);		/* send actual signal and suspend process */

    /*
     * start back up again
     */
    signal(SIGTSTP, tstp);
    crmode();
    noecho();
#ifdef TIOCGLTC
    if (Got_ltc && Orig_dsusp == ('Y' & 037))
    {
	Ltc.t_dsuspc = Ltc.t_suspc;
	ioctl(0, TIOCSLTC, &Ltc);
    }
#endif
    wrefresh(curscr);
}
#endif

/*
 * playit:
 *	The main loop of the program.  Loop until the game is over,
 *	refreshing things and looking at the proper times.
 */
playit()
{
    register char *opts;

    /*
     * set up defaults for slow terminals
     */

#ifndef _WIN32
    if (baudrate() <= 1200)
    {
	Terse = TRUE;
	Jump = TRUE;
	See_floor = FALSE;
    }
    if (tigetstr("el") == NULL)
	Inv_type = INV_CLEAR;

#endif
    /*
     * parse environment declaration of options
     */
#ifdef _WIN32
    opts = jec_win_env("ROGUEOPTS");
#else
    opts = getenv("ROGUEOPTS");
#endif
    if (opts != NULL) parse_opts(opts);
#ifdef _WIN32
    free(opts);
#endif

    Oldpos = Hero;
    Oldrp = roomin(&Hero);
    while (Playing)
	command();			/* Command execution */
    endit();
}

/*
 * quit:
 *	Have player make certain, then exit.
 */
quit(sig)
int sig;
{
    register int oy, ox;

    /*
     * Reset the signal in case we got here via an interrupt
     */
    if (!Q_comm)
	Mpos = 0;
    getyx(curscr, oy, ox);
    msg(JSTR("本当に終了してよいのですか？ y/n ", "really quit?"));
    if (readchar() == 'y')
    {
#ifndef _WIN32
	if (!Q_comm)
	    sigsetmask(0);
#endif
	signal(SIGINT, leave);
	clear();
	sprintf(Prbuf, JSTR("所持金は＄%d", "You quit with %d gold pieces"), Purse);
	mvaddstr(0, 40 - jrogue_text_width(Prbuf) / 2, Prbuf);
	score(Purse, 1, 0);
    }
    else
    {
	move(0, 0);
	clrtoeol();
	status();
	move(oy, ox);
	refresh();
	Mpos = 0;
	Count = 0;
	To_death = FALSE;
    }
}

/*
 * leave:
 *	Leave quickly, but curteously
 */
leave(sig)
int sig;
{
    static char buf[BUFSIZ];

    setbuf(stdout, buf);	/* throw away pending output */
    if (!isendwin())
    {
	mvcur(0, COLS - 1, LINES - 1, 0);
	jec_endwin();
    }
    putchar('\n');
    my_exit(0);
}

/*
 * shell:
 *	Let them escape for a while
 */
shell()
{
    register int pid;
    register char *sh;
    extern int (*tstp_handler)();
    int ret_status;

    /*
     * A saved game being played back runs no shell and leaves the
     * terminal alone: it only takes the keys that ended the one it ran
     */
    if (rg_playing())
    {
	After = FALSE;
	wait_for('\n');
	return;
    }
    /*
     * Set the terminal back to original mode
     */
    move(LINES-1, 0);
    refresh();
    jec_endwin();
#ifdef TIOCGLTC
    Ltc.t_dsuspc = Orig_dsusp;
    ioctl(1, TIOCSLTC, &Ltc);
#endif
    putchar('\n');
#ifdef SIGTSTP
    signal(SIGTSTP, tstp_handler == (int (*)()) SIG_IGN ? SIG_IGN : SIG_DFL);
#endif
    In_shell = TRUE;
    After = FALSE;
    sh = getenv("SHELL");
    fflush(stdout);
    /*
     * Fork and do a shell
     */
#ifdef _WIN32
    jec_win_shell();
    In_shell = FALSE;
    printf(JSTR("\n［リターンを押してください］", "\n[Press return to continue]"));
    fflush(stdout);
    {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) continue;
        clearerr(stdin);
        /* Resume in the original game mode, not the child's console mode.
           Even on EOF restore the screen before normal EOF/autosave logic. */
        (void)reset_prog_mode();
        jec_win_console_begin();
        noecho(); crmode(); nonl(); keypad(stdscr, TRUE);
        clearok(stdscr, TRUE);
        touchwin(stdscr);
        refresh();
        if (c == EOF) auto_save(0);
    }
    /* Record the same shell-return byte consumed by the Unix path. */
    rg_key('\n');
#else
    if ((pid = fork()) < 0)
	perror("forking shell");
    if (pid == 0)
    {
	signal(SIGINT, SIG_DFL);
	close(Fd);
#ifdef SIGXFSZ
	signal(SIGXFSZ, SIG_DFL);
#endif
	signal(SIGHUP, SIG_DFL);
	execl(sh == NULL ? "/bin/sh" : sh, "shell", "-i", (char *) 0);
	perror("No shelly");
	exit(-1);
    }
    else
    {
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	while (pid > 0 && waitpid(pid, &ret_status, 0) != pid
	    && errno != ECHILD)
	    continue;
#ifdef notdef
	signal(SIGINT, quit);
#else
	signal(SIGINT, SIG_IGN);
#endif
	signal(SIGQUIT, endit);
#ifdef SIGTSTP
	signal(SIGTSTP, tstp_handler);
#endif
	printf(JSTR("\n［リターンを押してください］", "\n[Press return to continue]"));
	fflush(stdout);
	noecho();
	crmode();
#ifdef TIOCGLTC
	Ltc.t_dsuspc = Ltc.t_suspc;
	ioctl(1, TIOCSLTC, &Ltc);
#endif
	In_shell = FALSE;
	wait_for('\n');
	wrefresh(curscr);
    }
#endif
}

/* Report an ordinary failure after restoring the terminal. Not called
 * from a signal handler: waiting for input there would be unsafe. */
void
jec_error_exit(int status)
{
#ifdef _WIN32
    jec_endwin();
    jec_win_pause_error();
#endif
    exit(status);
}

/*
 * my_exit:
 *	Leave the process properly
 */
my_exit(st)
int st;
{
    if (rg_playing())		/* a file being played back is cut short */
	rg_refuse(JSTR("セーブファイルの再生が中断されました。", "Sorry, saved game was not played back."));
#ifdef TIOCGLTC
    if (Got_ltc)
    {
	Ltc.t_dsuspc = Orig_dsusp;
	ioctl(1, TIOCSLTC, &Ltc);
    }
#endif
    if (st) jec_error_exit(st);
    exit(st);
}
