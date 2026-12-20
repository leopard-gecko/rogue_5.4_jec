/*
 * save and restore routines
 *
 * @(#)save.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <string.h>
#include <term.h>

#include "rogue.h"
#define NSIG 32

typedef struct stat STAT;

extern char version[], encstr[], *strerror();

static char Frob;

static STAT Sbuf;

/*
 * save_it:
 *	Ask where to save the game, and save it
 */
save_it()
{
    register FILE *savef = NULL;
    register int c;
    char buf[MAXSTR];

    /*
     * get file name
     */
    Mpos = 0;
over:
    if (File_name[0] != '\0')
    {
	for (;;)
	{
            char prompt[JEC_MSG_BYTES] = "";
            char display[MAXSTR];
            strcpy(display, File_name);
            jec_clean_message(display);
            jrogue_text_append_labeled(prompt, sizeof prompt, NUMCOLS - 8,
                JSTR("ファイル名（", "save file ("), display,
                JSTR("）でセーブしますか？ ", ")? "));
            msg("%s", prompt);
	    c = readchar();
	    Mpos = 0;
	    if (c == ESCAPE)
	    {
		msg("");
		return FALSE;
	    }
	    else if (c == 'n' || c == 'N' || c == 'y' || c == 'Y')
		break;
	    else
		msg(JSTR("'Y'か'N'で答えてください。（ESCでキャンセル）", "please answer Y or N"));
	}
	if (c == 'y' || c == 'Y')
	{
	    addstr(JSTR("はい\n", "Yes\n"));
	    if (refresh() != ERR)
		jec_delay_ms(200);	/* Keep the original reply visible. */
	    strcpy(buf, File_name);
	    goto gotfile;
	}
    }

    do
    {
	Mpos = 0;
	msg(JSTR("ファイル名：", "file name: "));
	buf[0] = '\0';
        c = jec_get_filename(buf, stdscr);
        if (c == QUIT)
        {
quit_it:
            msg("");
            return FALSE;
        }
        if (c != NORM || !buf[0]) {
            Mpos = 0;
            msg(JSTR("不正なファイル名、または79バイト超過です。 --続く--",
                     "Invalid filename or path exceeds 79 bytes. --More--"));
            wait_for(' ');
            Mpos = 0;
            continue;
        }
	Mpos = 0;
gotfile:
        /* Never unlink or replace the score file, even after an overwrite
         * confirmation. The user can choose another filename. */
        if (jec_score_path(buf)) {
            Mpos = 0;
            msg(JSTR("スコアファイルをセーブ先に指定できません。",
                     "The score file cannot be used as a save file."));
            return FALSE;
        }
	/*
	 * test to see if the file exists
	 */
	if (stat(buf, &Sbuf) >= 0)
	{
	    for (;;)
	    {
		msg(JSTR("そのファイルは存在します。上書きしますか？", "File exists.  Do you wish to overwrite it?"));
		Mpos = 0;
		if ((c = readchar()) == ESCAPE)
		    goto quit_it;
		if (c == 'y' || c == 'Y')
		    break;
		else if (c == 'n' || c == 'N')
		    goto over;
		else
		    msg(JSTR("'Y'か'N'で答えてください。（ESCでキャンセル）", "Please answer Y or N"));
	    }
	    {
            char shown[JEC_MSG_BYTES] = "";
            jrogue_text_append_labeled(shown, sizeof shown, NUMCOLS - 8,
                JSTR("ファイル名：", "file name: "), buf, "");
            msg("%s", shown);
        }
	    jec_delay_ms(200);	/* Keep the original overwrite notice visible. */
	    if ((Sbuf.st_mode & S_IFMT) == S_IFREG)
		unlink(buf);
	}
	strcpy(File_name, buf);
	c = open(File_name, O_WRONLY|O_CREAT|O_EXCL, 0400);
	if ((savef = c < 0 ? NULL : fdopen(c, "wb")) == NULL)
	    msg(JSTR("セーブできません：%s", "%s"), strerror(errno));
    } while (savef == NULL);

    save_file(savef);
    c = errno;
    unlink(File_name);
    touchwin(stdscr);
    msg(JSTR("セーブできません：%s", "%s"), strerror(c));
    return FALSE;
}

/*
 * auto_save:
 *	Automatically save a file.  This is used if a HUP signal is
 *	recieved
 */
auto_save(sig)
int sig;
{
    register FILE *savef;
    register int i;

#ifdef _WIN32
    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);
#else
    for (i = 0; i < NSIG; i++)
        signal(i, SIG_IGN);
#endif
    if (rg_playing())		/* a file being played back is cut short */
    {
        /* Do not enter the blocking Windows error prompt from a signal
         * handler or at EOF. Leave the replay source intact. */
        jec_endwin();
        puts(JSTR("セーブファイルの再生が中断されました。",
                  "Sorry, saved game was not played back."));
        exit(1);
    }
#ifdef notdef
    if (sig != 0)		/* only the end of the input saves */
#endif
	File_name[0] = '\0';
    if (stat(File_name, &Sbuf) >= 0 && (Sbuf.st_mode & S_IFMT) == S_IFREG)
	unlink(File_name);
    if (File_name[0] != '\0'
	&& (i = open(File_name, O_WRONLY|O_CREAT|O_EXCL, 0400)) >= 0
	&& (savef = fdopen(i, "wb")) != NULL
	&& !save_file(savef))
	    unlink(File_name);
    jec_endwin();
    exit(1);
}

/*
 * save_file:
 *	Write the saved game on the file
 */
save_file(savef)
register FILE *savef;
{
    extern int (*tstp_handler)();
    register int y;

    mvcur(0, COLS - 1, LINES - 1, 0);
#ifdef _WIN32
    clrtoeol(); refresh();
#else
    if (tigetstr("el") == NULL)
	putchar('\n');
    else
	putp(tigetstr("el"));
#endif
    jec_endwin();
#ifdef SIGTSTP
    signal(SIGTSTP, tstp_handler == (int (*)()) SIG_IGN ? SIG_IGN : SIG_DFL);
#endif
#ifdef TIOCGLTC
    Ltc.t_dsuspc = Orig_dsusp;
    ioctl(1, TIOCSLTC, &Ltc);
#endif
#ifndef _WIN32
    chmod(File_name, 0400);
#endif
    /*
     * DO NOT DELETE.  This forces stdio to allocate the output buffer
     * so that malloc doesn't get confused on restart
     */
    Frob = rnd(256);
    fwrite(&Frob, sizeof Frob, 1, savef);

    if (!rg_save(savef))
    {
	fclose(savef);
	Frob = 0;
	return FALSE;
    }
    y = ferror(savef);
    if (fclose(savef) == EOF || y)
    {
	Frob = 0;		/* the scores' key, as it was */
	return FALSE;
    }
    exit(rg_fresh() ? 1 : 0);	/* 0 is not for a file that was only read */
}

/*
 * restore:
 *	Restore a saved game from a file with elaborate checks for file
 *	integrity from cheaters
 */
restore(file, envp)
register char *file;
char **envp;
{
    register int inf;
    register bool syml;
    register int (*savesig)();
    char fb;
#ifndef _WIN32
    extern char **environ;
#endif
    char buf[MAXSTR], name[MAXSTR];
#ifdef _WIN32
    struct _stat64 sbuf2;
#else
    STAT sbuf2;
#endif

    if (strcmp(file, "-r") == 0)
	file = strcpy(name, File_name);

#ifdef SIGTSTP
    /*
     * If a process can be suspended, this code wouldn't work
     */
    savesig = signal(SIGTSTP, SIG_IGN);
#endif

    if (jec_score_path(file)) {
        fputs(JSTR("スコアファイルから冒険を再開できません。\n",
                   "The score file cannot be restored as a saved game.\n"), stderr);
        return FALSE;
    }
    if ((inf = open(file, O_RDONLY|O_NONBLOCK)) < 0)
    {
#ifdef _WIN32
        fprintf(stderr, JSTR("セーブファイルを開けません：%s\n",
                             "Cannot open saved game: %s\n"), strerror(errno));
#else
        perror(file);
#endif
        return FALSE;
    }
    if (
#ifdef _WIN32
        _fstat64(inf, &sbuf2) < 0 || sbuf2.st_size > LONG_MAX
#else
        fstat(inf, &sbuf2) < 0
#endif
        || (sbuf2.st_mode & S_IFMT) != S_IFREG)
    {
        puts(JSTR("セーブファイルを読み込めません。", "Cannot read saved game."));
        goto failed;
    }
    syml = is_symlink(file);

    fflush(stdout);
    if (read(inf, &Frob, sizeof Frob) != sizeof Frob) {
        puts(JSTR("セーブファイルが破損しています。", "Sorry, saved game is damaged."));
        goto failed;
    }
    fb = Frob;
    if (encread(buf, (unsigned) strlen(version) + 1, inf) != strlen(version) + 1
	|| strcmp(buf, version) != 0)
    {
	printf(JSTR("このセーブファイルは異なるバージョンのものです。\n", "Sorry, saved game is out of date.\n"));
	goto failed;
    }

    sbuf2.st_size -= sizeof Frob;
    if (lseek(inf, (long) sizeof Frob, 0) < 0) {
        puts(JSTR("セーブファイルを読み込めません。", "Cannot read saved game."));
        goto failed;
    }
    Frob = fb;
    if (!rg_load(inf, (long) sbuf2.st_size))
	goto failed;
    if (!rg_checking() && strlen(file) >= MAXSTR) {
        puts(JSTR("セーブファイルのパスが79バイトを超えています。",
                  "Save file path exceeds 79 bytes."));
        goto failed;
    }
    Frob = 0;			/* as it is in a game that was not saved */
    /*
     * we do not close the file so that we will have a hold of the
     * inode for as long as possible
     */

    /*
     * defeat multiple restarting from the same place
     */
#ifdef MASTER
    if (!Wizard)
#endif
	if (
#ifdef _WIN32
        !jec_win_regular(inf)
#else
        (sbuf2.st_nlink != 1 || syml)
#endif
        && !rg_checking())
	{
	    printf(JSTR("リンクされたセーブファイルからは再開できません。\n", "Cannot restore from a linked file\n"));
	    goto failed;
	}

#ifdef SIGTSTP
    signal(SIGTSTP, savesig);
#endif

#ifndef _WIN32
    environ = envp;
#endif
    if (strlen(file) < MAXSTR)
	strcpy(File_name, file);
    if (!rg_checking()) jec_remember_restored_save(file);
    srand(getpid());
    if (rg_play(file, inf, sbuf2.st_mtime))
        return TRUE;
failed:
    Frob = 0;
    close(inf);
#ifdef SIGTSTP
    signal(SIGTSTP, savesig);
#endif
    return FALSE;
}

/*
 * encwrite:
 *	Perform an encrypted write
 */
encwrite(start, size, outf)
register char *start;
unsigned int size;
FILE *outf;
{
    register char *e1, *e2;
    register int temp;
    char fb;
    extern char statlist[];

    e1 = encstr;
    e2 = statlist;
    fb = Frob;

    while (size--)
    {
	putc(*start++ ^ *e1 ^ *e2 ^ fb, outf);
	temp = *e1++;
	fb += *e2++ * temp;
	if (*e1 == '\0')
	    e1 = encstr;
	if (*e2 == '\0')
	    e2 = statlist;
    }
}

/*
 * encread:
 *	Perform an encrypted read
 */
encread(start, size, inf)
register char *start;
unsigned int size;
int inf;
{
    register char *e1, *e2;
    register int temp;
    register int read_size, got = 0;
    char fb;
    extern char statlist[];

    fb = Frob;

    for (read_size = 0; read_size < size; read_size += got) {
        do {
            got = read(inf, start + read_size, size - read_size);
        } while (got < 0 && errno == EINTR);
        if (got <= 0) break;
    }
    if (got < 0) return -1;
    if (read_size == 0) return 0;
    size = read_size;

    e1 = encstr;
    e2 = statlist;

    while (size--)
    {
	*start++ ^= *e1 ^ *e2 ^ fb;
	temp = *e1++;
	fb += *e2++ * temp;
	if (*e1 == '\0')
	    e1 = encstr;
	if (*e2 == '\0')
	    e2 = statlist;
    }
    return read_size;
}

/*
 * read_scrore
 *	Read in the score file
 */
rd_score(top_ten, fd)
SCORE *top_ten;
int fd;
{
    return encread((char *) top_ten, Numscores * sizeof (SCORE), fd);
}

/*
 * write_scrore
 *	Read in the score file
 */
wr_score(top_ten, outf)
SCORE *top_ten;
FILE *outf;
{
    encwrite((char *) top_ten, Numscores * sizeof (SCORE), outf);
}
