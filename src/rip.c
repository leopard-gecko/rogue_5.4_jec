/*
 * File for the fun ends
 * Death or a total win
 *
 * @(#)rip.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <time.h>
#include <signal.h>
#include <sys/types.h>
#ifndef _WIN32
#include <sys/time.h>
#include <sys/resource.h>
#include <pwd.h>
#endif
#include <ctype.h>
#include "rogue.h"
#include "jec_win_console.h"
#include "jec_win_launch.h"

#include <fcntl.h>

static char *reason[] = {
    "killed",
    "quit",
    "A total winner",
    "killed with Amulet"
};

/* Translation is a view of the original death code.  Keep killname()
 * unchanged for the English display and record verification. */
static char *
death_name_ja(char monst)
{
    if (monst >= 'A' && monst <= 'Z')
        return jec_monster(monst - 'A');
    switch (monst) {
    case 'a': return "矢";
    case 'b': return "ボルト";
    case 'd': return "毒投げ矢";
    case 'h': return "寒さ";
    case 's': return "飢え";
    default: return "驚くべきアナグマのウォリー";
    }
}

static char *
death_phrase_ja(char monst)
{
    return monst >= 'A' && monst <= 'Z' ? "と戦いて死す" : "により死す";
}

/* Shared Japanese suffix for the on-screen table and -s.
 * Do not translate or abbreviate the name kept in the score file. */
static void
score_suffix_ja(char *buf, size_t size, SCORE *scp)
{
    char monst = (char)scp->sc_monster;
    if (scp->sc_flags == 0 || scp->sc_flags == 3)
        snprintf(buf, size, ": 地下%d階にて%s%s%s", scp->sc_level,
            scp->sc_flags == 3 ? "魔除けを手に、" : "",
            death_name_ja(monst), death_phrase_ja(monst));
    else
        snprintf(buf, size, ": 地下%d階にて%s", scp->sc_level,
            scp->sc_flags == 1 ? "逃亡す" : "完全勝利者");
}

#define Replay_prompt JSTR("[rで再プレイ、その他のキーで終了]", "[Hit any key to quit, 'r' to replay]")

/*
 * score:
 *	Figure score and post it.
 */
/* VARARGS2 */
score(amount, flags, monst)
int amount;
int flags;
char monst;
{
    register SCORE *scp;
    register int i;
    register SCORE *sc2;
    register SCORE *top_ten, *endp;
    register FILE *outf;
    int (*fp)();
    int (*oint)(), (*oquit)();
    int uid;
    int listing = flags < 0 && Jec_color ? jec_listing_colors() : 0;
    bool locked = TRUE;
    bool norec;
    char *why;
#ifndef _WIN32
    struct rlimit lim;
    sigset_t set, oset, hold, ohold;
#endif

    if (flags >= 0)		/* nothing ends a game before its score is written */
    {
	oint = signal(SIGINT, SIG_IGN);
#ifndef _WIN32
	oquit = signal(SIGQUIT, SIG_IGN);
	sigemptyset(&hold);	/* a hangup or a terminate waits for it */
	sigaddset(&hold, SIGHUP);
	sigaddset(&hold, SIGTERM);
	sigprocmask(SIG_BLOCK, &hold, &ohold);
#endif
    }
    norec = !rg_result(amount, flags, monst);
    start_score();

    if (flags >= 0)
    {
	if (Hw != NULL) {
#ifdef _WIN32
            jec_win_forget_window(Hw);
#endif
	    delwin(Hw);
            Hw = NULL;
        }
    }

    outf = NULL;
    top_ten = NULL;
    if (Fd >= 0 && (outf = fdopen(Fd, "wb")) != NULL)
	top_ten = (SCORE *) malloc(Numscores * sizeof (SCORE));
    if (top_ten == NULL)
    {
	if (outf != NULL) {
	    fclose(outf);
	    Fd = -1;
	}
	if (flags >= 0
#ifdef MASTER
	    || Wizard
#endif
	    )
	    goto play_again;
	return;
    }
    memset((char *) top_ten, 0, Numscores * sizeof (SCORE));
    endp = &top_ten[Numscores];
    for (scp = top_ten; scp < endp; scp++)
    {
	scp->sc_score = 0;
	for (i = 0; i < MAXSTR; i++)
	    scp->sc_name[i] = rnd(255);
	scp->sc_flags = RN;
	scp->sc_level = RN;
	scp->sc_monster = RN;
	scp->sc_uid = RN;
    }
    if (!Noscore)
	locked = lock_score();	/* closing the file lets it go */
    why = locked ? NULL : JSTR("がロック中です", "was kept locked");
    i = rd_score(top_ten, Fd);
    if (i < 0)
    {
	fclose(outf);		/* which lets the lock go */
        outf = NULL;
        Fd = -1;
	locked = FALSE;
	why = JSTR("を読み込めません", "could not be read");
    }
    for (scp = sc2 = top_ten; scp < endp; scp++)
	if ((char *) (scp + 1) - (char *) top_ten <= i && scp->sc_score != 0
	    && scp->sc_flags <= 3)
		*sc2++ = *scp;
    while (sc2 < endp)
	sc2++->sc_score = 0;
    /*
     * Insert her in list if need be
     */
    sc2 = NULL;
    if (Noscore || why != NULL)
	goto display;
    uid = getuid();
    if (amount > (unsigned short) ~0)	/* all that sc_score holds */
	amount = (unsigned short) ~0;
    for (scp = top_ten; scp < endp; scp++)
	if (amount > scp->sc_score)
	    break;
	else if (!Allscore &&	/* only one score per nowin uid */
	    flags != 2 && scp->sc_uid == uid && scp->sc_flags != 2)
		scp = endp;
    if (scp < endp)
    {
	if (flags != 2 && !Allscore)
	{
	    for (sc2 = scp; sc2 < endp; sc2++)
	    {
		if (sc2->sc_uid == uid && sc2->sc_flags != 2)
		    break;
	    }
	    if (sc2 >= endp)
		sc2 = endp - 1;
	}
	else
	    sc2 = endp - 1;
	while (sc2 > scp)
	{
	    *sc2 = sc2[-1];
	    sc2--;
	}
	scp->sc_score = amount;
	strncpy(scp->sc_name, Whoami, MAXSTR);
	scp->sc_flags = flags;
	if (flags == 2)
	    scp->sc_level = Max_level;
	else
	    scp->sc_level = Level;
	scp->sc_monster = monst;
	scp->sc_uid = uid;
	sc2 = scp;
    }
    fseek(outf, 0L, 0);
    /*
     * Update the list file
     */
#ifndef _WIN32
    if (getrlimit(RLIMIT_FSIZE, &lim) == 0
	&& lim.rlim_cur < Numscores * sizeof (SCORE))
	    sc2 = NULL;
#endif
    if (sc2 != NULL)
    {
	fp = signal(SIGINT, SIG_IGN);
#ifndef _WIN32
	sigfillset(&set);
	sigprocmask(SIG_BLOCK, &set, &oset);
#endif
	wr_score(top_ten, outf);
	fflush(outf);
#ifndef _WIN32
	sigprocmask(SIG_SETMASK, &oset, (sigset_t *) NULL);
#endif
	signal(SIGINT, fp);
    }
    fclose(outf);
    outf = NULL;
    Fd = -1;
display:
    /* A replay supervisor can live for many games: release even the
       no-score/locked-file paths before waiting for the next game. */
    if (outf != NULL) {
        fclose(outf);
        Fd = -1;
    }
    if (flags >= 0 && sc2 == NULL && !Tombstone && why == NULL)
	goto play_again;
    /*
     * Print the list
     */
    if (flags >= 0)
    {
	if (why != NULL)
	{
	    move(LINES - 4 - Numscores, 0);
	    clrtoeol();
	    printw(JSTR("スコアファイル%s%s。", "The score file %s%s."), why,
                Noscore ? "" : JSTR("（記録されません）", ", and this score is not in it"));
	}
	move(LINES - 3 - Numscores, 0);
	jec_score_style(JEC_TITLE);
	if (Jec_ja)
        {
            if (Numscores == 10)
                printw("トップテン %s:", Allscore ? "スコア" : "冒険者");
            else
                printw("%s 上位%d件", Allscore ? "スコア" : "冒険者", (int)Numscores);
        }
        else
            printw("Top %s %s:", Numname, Allscore ? "Scores" : "Rogueists");
	move(LINES - 2 - Numscores, 0);
	jec_score_style(JEC_COLUMNS);
	printw("%s", JSTR("    得点 名前", "   Score Name"));
	move(LINES - 1 - Numscores, 0);
    }
    else
    {
	if (why != NULL)
	    printf(JSTR("スコアファイル%s%s。\n", "The score file %s%s.\n"), why,
                Noscore ? "" : JSTR("（記録されません）", ", and this score is not in it"));
	jec_listing_style(JEC_TITLE, listing);
	if (Jec_ja)
        {
            if (Numscores == 10)
                printf("トップテン %s:", Allscore ? "スコア" : "冒険者");
            else
                printf("%s 上位%d件", Allscore ? "スコア" : "冒険者", (int)Numscores);
        }
        else
            printf("Top %s %s:", Numname, Allscore ? "Scores" : "Rogueists");
	putchar('\n');
	jec_listing_style(JEC_COLUMNS, listing);
	printf("%s", JSTR("    得点 名前", "   Score Name"));
	putchar('\n');
    }
    if (flags >= 0)
        jec_score_style(JEC_NORMAL);
    else
        jec_listing_style(JEC_ROW, listing);
    i = LINES - Numscores - 1;
    for (scp = top_ten; scp < endp; scp++)
    {
	if (!scp->sc_score || scp->sc_flags > 3)
	    break;
	scp->sc_name[MAXSTR - 1] = '\0';
	jec_clean_message(scp->sc_name);
	if (flags >= 0)
	{
	    move(i++, 0);
	    jec_score_style(sc2 == scp ? JEC_CURRENT : JEC_ROW);
	    if (Jec_ja)
            {
                char suffix[JEC_MSG_BYTES];
                score_suffix_ja(suffix, sizeof suffix, scp);
                printw("%2d %5d %s%s", (int)(scp - top_ten) + 1,
                    scp->sc_score, scp->sc_name, suffix);
            }
            else
            {
                printw("%2d %5d %s: %s on level %d", (int)(scp - top_ten) + 1,
                    scp->sc_score, scp->sc_name, reason[scp->sc_flags],
                    scp->sc_level);
                if (scp->sc_flags == 0 || scp->sc_flags == 3)
                    printw(" by %s", killname((char)scp->sc_monster, TRUE));
            }
            printw("\n");
	    jec_score_style(JEC_NORMAL);
	}
	else
	{
	    if (Jec_ja)
            {
                char suffix[JEC_MSG_BYTES];
                score_suffix_ja(suffix, sizeof suffix, scp);
                printf("%2d %5d %s%s", (int)(scp - top_ten) + 1,
                    scp->sc_score, scp->sc_name, suffix);
            }
            else
            {
                printf("%2d %5d %s: %s on level %d", (int)(scp - top_ten) + 1,
                    scp->sc_score, scp->sc_name, reason[scp->sc_flags],
                    scp->sc_level);
                if (scp->sc_flags == 0 || scp->sc_flags == 3)
                    printf(" by %s", killname((char)scp->sc_monster, TRUE));
            }
            printf("\n");
	}
    }
    if (flags < 0)
        jec_listing_style(JEC_NORMAL, listing);
    if (flags >= 0)
    {
play_again:
	free((char *) top_ten);
	if (flags >= 0)		/* the last wait can be cut short */
	{
	    signal(SIGINT, oint);
#ifndef _WIN32
	    signal(SIGQUIT, oquit);
	    sigprocmask(SIG_SETMASK, &ohold, (sigset_t *) NULL);
#endif
	}
	mvaddstr(LINES - 1, 40 - jrogue_text_width(Replay_prompt) / 2, Replay_prompt);
	wrefresh(stdscr);
	flush_type();
	i = readchar();
	move(LINES - 1, 0);
	clrtoeol();
	wrefresh(stdscr);
	jec_endwin();
#ifdef TIOCGLTC
	if (Got_ltc)
	{
	    Ltc.t_dsuspc = Orig_dsusp;
	    ioctl(1, TIOCSLTC, &Ltc);
	}
#endif
	if (norec) {
	    printf("%s", JSTR("このゲームの操作記録を書き込めませんでした。\n", "Sorry, no record of this game could be written.\n"));
#ifdef _WIN32
            jec_win_pause_record_error(i == 'r' || i == 'R');
#endif
        }
	if (i == 'r' || i == 'R')
	    replay();
	exit(0);
    }
    free((char *) top_ten);
}

/*
 * lock_score:
 *	Lock the score file, waiting up to LOCKWAIT seconds for a game
 *	that has it locked, and return TRUE if it is locked now.  A game
 *	that is stopped keeps its lock for as long as it is stopped, and
 *	a lock cannot be taken from it.  The table is not written without
 *	the lock: score() leaves the score out, and says so.
 *
 *	lockf() gives the lock to the games that wait for it one at a
 *	time, in turn, and an alarm ends the wait.  Games that looked for
 *	the lock now and again would give up together and write over each
 *	other's scores.  The alarm goes off again every second after the
 *	first, in case that came before the wait had begun.
 */
#define LOCKWAIT	10

static
lock_late(sig)
int sig;
{
}

lock_score()
{
#ifdef _WIN32
    return jec_win_lock(Fd);
#else
    struct sigaction sa, osa;
    struct itimerval it;
    sigset_t set;
    bool locked;

    sa.sa_handler = lock_late;		/* which does not start lockf() again */
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGALRM, &sa, &osa);
    sigemptyset(&set);			/* the game may have been started */
    sigaddset(&set, SIGALRM);		/* with the alarm held back */
    sigprocmask(SIG_UNBLOCK, &set, (sigset_t *) NULL);
    it.it_value.tv_sec = LOCKWAIT;
    it.it_interval.tv_sec = 1;
    it.it_value.tv_usec = it.it_interval.tv_usec = 0;
    setitimer(ITIMER_REAL, &it, (struct itimerval *) NULL);
    locked = lockf(Fd, F_LOCK, 0L) == 0;
    it.it_value.tv_sec = it.it_interval.tv_sec = 0;
    setitimer(ITIMER_REAL, &it, (struct itimerval *) NULL);
    sigaction(SIGALRM, &osa, (struct sigaction *) NULL);
    return locked;
#endif
}

/*
 * death:
 *	Do something really fun when he dies
 */
death(monst)
char monst;
{
    register int dum;
    register char *killer;
    register struct tm *lt;
    register int col;
    static time_t date;
    struct tm *localtime();

    signal(SIGINT, SIG_IGN);
    Purse -= Purse / 10;
    signal(SIGINT, leave);
    clear();
    if (!Tombstone)
    {
	if (Jec_ja)
            snprintf(Prbuf, 2*MAXSTR, "%s%s。 ＄%d",
                death_name_ja(monst), death_phrase_ja(monst), Purse);
        else
            sprintf(Prbuf, "Killed by %s with %d gold", killname(monst, TRUE), Purse);
        mvaddstr(1, center(Prbuf), Prbuf);
    }
    else
    {
	jec_grave();
	killer = JSTR(death_name_ja(monst), killname(monst, FALSE));
	col = center("________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______");
	mvaddstr(0, col, "              __________");
	mvaddstr(1, col, "             /          \\");
	mvaddstr(2, col, JSTR("            /            \\", "            /    REST    \\"));
	mvaddstr(3, col, JSTR("           /              \\", "           /      IN      \\"));
	mvaddstr(4, col, JSTR("          /                \\", "          /     PEACE      \\"));
	mvaddstr(5, col, "         /                  \\");
	mvaddstr(6, col, "         |                  |");
	mvaddstr(7, col, "         |                  |");
	if (Jec_ja)
            mvaddstr(8, col, "         |                  |");
        else if (monst == 's' || monst == 'h')
	    mvaddstr(8, col, "         |     killed by    |");
	else
	    mvprintw(8, col, "         |    killed by a%-1.1s  |",
		vowelstr(killer));
	mvaddstr(9, col, "         |                  |");
	mvaddstr(10, col, "         |                  |");
	mvaddstr(11, col, "        *|     *  *  *      | *");
	mvaddstr(12, col, "________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______");
	jec_ground(col);
        if (Jec_ja)
        {
            mvaddstr(3, center("安らかに"), "安らかに");
            mvaddstr(4, center("眠れ"), "眠れ");
            mvaddstr(8, center(killer), killer);
            mvaddstr(9, center(death_phrase_ja(monst)), death_phrase_ja(monst));
        }
	mvaddstr(6, center(Whoami), Whoami);
	sprintf(Prbuf, JSTR("＄%d", "%d Au"), Purse);
	mvaddstr(7, center(Prbuf), Prbuf);
	time(&date);
	lt = localtime(&date);
	if (!Jec_ja) mvaddstr(9, center(killer), killer);
	sprintf(Prbuf, "%4d", 1900 + lt->tm_year);
	mvaddstr(10, center(Prbuf), Prbuf);
	jec_score_style(JEC_NORMAL);
    }
    move(LINES - 1, 0);
    refresh();
    score(Purse, Amulet ? 3 : 0, monst);
    /*NOTREACHED*/
}

/*
 * center:
 *	Return the index to center the given string
 */
int
center(str)
char *str;
{
    int len;

    len = jrogue_text_width(str) / 2;
    return 40 - len;
}

/*
 * total_winner:
 *	Code for a winner
 */
int Endsig;			/* a signal ended the wait for a space */

static void
endwait(sig)
int sig;
{
    Endsig = sig;
}

total_winner()
{
    register THING *obj;
    register struct obj_info *op;
    register int worth;
    register int oldpurse;
#ifndef _WIN32
    struct sigaction sa, oterm, oquit;
#endif

    clear();
    jec_victory();
    addstr("                                                               \n");
    addstr("  @   @               @   @           @          @@@  @     @  \n");
    addstr("  @   @               @@ @@           @           @   @     @  \n");
    addstr("  @   @  @@@  @   @   @ @ @  @@@   @@@@  @@@      @  @@@    @  \n");
    addstr("   @@@@ @   @ @   @   @   @     @ @   @ @   @     @   @     @  \n");
    addstr("      @ @   @ @   @   @   @  @@@@ @   @ @@@@@     @   @     @  \n");
    addstr("  @   @ @   @ @  @@   @   @ @   @ @   @ @         @   @  @     \n");
    addstr("   @@@   @@@   @@ @   @   @  @@@@  @@@@  @@@     @@@   @@   @  \n");
    addstr("                                                               \n");
    jec_victory_accent();
    addstr(JSTR("     おめでとう！  君はようやく太陽の光のもとにたどりついた。  \n", "     Congratulations, you have made it to the light of day!    \n"));
    jec_standend(stdscr);
    jec_victory_accent();
    addstr(JSTR("\n     そして、運命の洞窟から生きて戻った精鋭の一人となった。\n", "\nYou have joined the elite ranks of those who have escaped the\n"));
    addstr(JSTR("     君は故郷へ帰り、すべての戦利品を売って大金を手に入れ、\n", "Dungeons of Doom alive.  You journey home and sell all your loot at\n"));
    addstr(JSTR("     戦士ギルドに迎え入れられたということである・・・。\n", "a great profit and are admitted to the Fighters' Guild.\n"));
    jec_standend(stdscr);
    mvaddstr(LINES - 1, 0, JSTR("--スペースを押してください--", "--Press space to continue--"));
    refresh();
#ifdef _WIN32
    rg_space();
#else
    sa.sa_handler = endwait;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, &oterm);
    sigaction(SIGQUIT, &sa, &oquit);
    rg_space();
    sigaction(SIGTERM, &oterm, NULL);
    sigaction(SIGQUIT, &oquit, NULL);
    if (Endsig != 0)
    {
	close(0);
	open("/dev/null", O_RDONLY);
    }
#endif
    clear();
    mvaddstr(0, 0, JSTR("    価値  持ちもの\n", "   Worth  Item\n"));
    oldpurse = Purse;
    for (obj = Pack; obj != NULL; obj = next(obj))
    {
	worth = 0;
	switch (obj->o_type)
	{
	    when FOOD:
		worth = 2 * obj->o_count;
	    when WEAPON:
		worth = Weap_info[obj->o_which].oi_worth;
		worth *= 3 * (obj->o_hplus + obj->o_dplus) + obj->o_count;
		obj->o_flags |= ISKNOW;
	    when ARMOR:
		worth = Arm_info[obj->o_which].oi_worth;
		worth += (9 - obj->o_arm) * 100;
		worth += (10 * (A_class[obj->o_which] - obj->o_arm));
		obj->o_flags |= ISKNOW;
	    when SCROLL:
		worth = Scr_info[obj->o_which].oi_worth;
		worth *= obj->o_count;
		op = &Scr_info[obj->o_which];
		if (!op->oi_know)
		    worth /= 2;
		op->oi_know = TRUE;
	    when POTION:
		worth = Pot_info[obj->o_which].oi_worth;
		worth *= obj->o_count;
		op = &Pot_info[obj->o_which];
		if (!op->oi_know)
		    worth /= 2;
		op->oi_know = TRUE;
	    when RING:
		op = &Ring_info[obj->o_which];
		worth = op->oi_worth;
		if (obj->o_which == R_ADDSTR || obj->o_which == R_ADDDAM ||
		    obj->o_which == R_PROTECT || obj->o_which == R_ADDHIT)
			if (obj->o_arm > 0)
			    worth += obj->o_arm * 100;
			else
			    worth = 10;
		if (!(obj->o_flags & ISKNOW))
		    worth /= 2;
		obj->o_flags |= ISKNOW;
		op->oi_know = TRUE;
	    when STICK:
		op = &Ws_info[obj->o_which];
		worth = op->oi_worth;
		worth += 20 * obj->o_charges;
		if (!(obj->o_flags & ISKNOW))
		    worth /= 2;
		obj->o_flags |= ISKNOW;
		op->oi_know = TRUE;
	    when AMULET:
		worth = 1000;
	}
	if (worth < 0)
	    worth = 0;
	printw("%c) %5d  %s\n", obj->o_packch, worth, inv_name(obj, FALSE));
	Purse += worth;
    }
    printw(JSTR("   %5d  金塊          ", "   %5d  Gold Pieces          "), oldpurse);
    refresh();
    score(Purse, 2, 0);
    my_exit(0);
}

/*
 * killname:
 *	Convert a code to a monster name
 */
char *
killname(monst, doart)
char monst;
bool doart;
{
    register struct h_list *hp;
    register char *sp;
    bool article;
    static char Prbuf[MAXSTR];
    static struct h_list nlist[] = {
	'a',	"arrow",		TRUE,
	'b',	"bolt",			TRUE,
	'd',	"dart",			TRUE,
	'h',	"hypothermia",		FALSE,
	's',	"starvation",		FALSE,
	'\0'
    };

    if (isupper((unsigned char) monst))
    {
	sp = Monsters[monst-'A'].m_name;
	article = TRUE;
    }
    else
    {
	sp = "Wally the Wonder Badger";
	article = FALSE;
	for (hp = nlist; hp->h_ch; hp++)
	    if (hp->h_ch == monst)
	    {
		sp = hp->h_desc;
		article = hp->h_print;
		break;
	    }
    }
    if (doart && article)
	sprintf(Prbuf, "a%s ", vowelstr(sp));
    else
	Prbuf[0] = '\0';
    strcat(Prbuf, sp);
    return Prbuf;
}

/*
 * replay:
 *	Play the game again
 */
replay()
{
#ifdef _WIN32
    int result;
    /* A failed fdopen may have left the score descriptor open. */
    if (Fd >= 0) {
        close(Fd);
        Fd = -1;
    }
    result = jec_win_replay();
    if (result != -1)
        exit(result);
    perror("replay");
    jec_error_exit(1);
#else
    execlp(Progname, Progname, (char *) 0);
    perror(Progname);
    exit(0);
#endif
}

/*
 * death_monst:
 *	Return a monster appropriate for a random death.
 */
char
death_monst()
{
    static char poss[] =
    {
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L',
	'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X',
	'Y', 'Z', 'a', 'b', 'h', 'd', 's',
	' '	/* This is provided to generate the "Wally the Wonder Badger"
		 * message for killer */
    };

    return poss[rnd(sizeof poss / sizeof (char))];
}
