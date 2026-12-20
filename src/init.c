/*
 * global variable initializaton
 *
 * @(#)init.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include "rogue.h"

/*
 * init_player:
 *	Roll her up
 */
init_player()
{
    register THING *obj;

    Pstats = Max_stats;
    Food_left = HUNGERTIME;
    /*
     * Give him some food
     */
    obj = new_item();
    obj->o_type = FOOD;
    obj->o_damage = obj->o_hurldmg = "0x0";
    obj->o_count = 1;
    add_pack(obj, TRUE);
    /*
     * And his suit of armor
     */
    obj = new_item();
    obj->o_type = ARMOR;
    obj->o_which = RING_MAIL;
    obj->o_damage = obj->o_hurldmg = "0x0";
    obj->o_arm = A_class[RING_MAIL] - 1;
    obj->o_flags |= ISKNOW;
    obj->o_count = 1;
    Cur_armor = obj;
    add_pack(obj, TRUE);
    /*
     * Give him his weaponry.  First a mace.
     */
    obj = new_item();
    init_weapon(obj, MACE);
    obj->o_hplus = 1;
    obj->o_dplus = 1;
    obj->o_flags |= ISKNOW;
    add_pack(obj, TRUE);
    Cur_weapon = obj;
    /*
     * Now a +1 bow
     */
    obj = new_item();
    init_weapon(obj, BOW);
    obj->o_hplus = 1;
    obj->o_flags |= ISKNOW;
    add_pack(obj, TRUE);
    /*
     * Now some arrows
     */
    obj = new_item();
    init_weapon(obj, ARROW);
    obj->o_count = rnd(15) + 25;
    obj->o_flags |= ISKNOW;
    add_pack(obj, TRUE);
}

/*
 * Contains defintions and functions for dealing with things like
 * potions and scrolls
 */

static char *Rainbow[] = {
    "amber",
    "aquamarine",
    "black",
    "blue",
    "brown",
    "clear",
    "crimson",
    "cyan",
    "ecru",
    "gold",
    "green",
    "grey",
    "magenta",
    "orange",
    "pink",
    "plaid",
    "purple",
    "red",
    "silver",
    "tan",
    "tangerine",
    "topaz",
    "turquoise",
    "vermilion",
    "violet",
    "white",
    "yellow",
};

static char *RainbowJa[] = {
    "こはく色", "淡い青緑色", "黒色", "青色",
    "茶色", "透明", "深紅色", "水色",
    "ベージュ色", "金色", "緑色", "灰色",
    "赤紫色", "オレンジ色", "ピンク色", "格子柄",
    "紫色", "赤色", "銀色", "淡い茶色",
    "みかん色", "淡褐色", "青緑色", "朱色",
    "すみれ色", "白色", "黄色"
};

#define NCOLORS (sizeof Rainbow / sizeof (char *))

static char *Sylls[] = {
    "a", "ab", "ag", "aks", "ala", "an", "app", "arg", "arze", "ash",
    "bek", "bie", "bit", "bjor", "blu", "bot", "bu", "byt", "comp",
    "con", "cos", "cre", "dalf", "dan", "den", "do", "e", "eep", "el",
    "eng", "er", "ere", "erk", "esh", "evs", "fa", "fid", "fri", "fu",
    "gan", "gar", "glen", "gop", "gre", "ha", "hyd", "i", "ing", "ip",
    "ish", "it", "ite", "iv", "jo", "kho", "kli", "klis", "la", "lech",
    "mar", "me", "mi", "mic", "mik", "mon", "mung", "mur", "nej",
    "nelg", "nep", "ner", "nes", "nes", "nih", "nin", "o", "od", "ood",
    "org", "orn", "ox", "oxy", "pay", "ple", "plu", "po", "pot",
    "prok", "re", "rea", "rhov", "ri", "ro", "rog", "rok", "rol", "sa",
    "san", "sat", "sef", "seh", "shu", "ski", "sna", "sne", "snik",
    "sno", "so", "sol", "sri", "sta", "sun", "ta", "tab", "tem",
    "ther", "ti", "tox", "trol", "tue", "turs", "u", "ulk", "um", "un",
    "uni", "ur", "val", "viv", "vly", "vom", "wah", "wed", "werg",
    "wex", "whon", "wun", "xo", "y", "yot", "yu", "zant", "zeb", "zim",
    "zok", "zon", "zum",
};

static char *SyllsJa[] = {
    "ア", "アブ", "アグ", "アクス", "アラ", "アン",
    "アプ", "アーグ", "アーゼ", "アッシュ", "ベク", "ビー",
    "ビット", "ビジョー", "ブル", "ボット", "ブ", "バイト",
    "コンプ", "コン", "コス", "クレ", "ダルフ", "ダン",
    "デン", "ド", "エ", "イープ", "エル", "エング",
    "エー", "エレ", "イーク", "エッシュ", "エブス", "ファ",
    "フィッド", "フライ", "フー", "ガン", "ガー", "グレン",
    "ゴップ", "グレ", "ハー", "ヒド", "イ", "イング",
    "イップ", "イッシュ", "イット", "アイト", "イブ", "ジョー",
    "コー", "クリ", "クリス", "ラー", "レック", "マー",
    "メ", "マイ", "マイク", "ミク", "モン", "ムング",
    "マー", "ネジュ", "ネルグ", "ネップ", "ナー", "ネス",
    "ネス", "ニー", "ニン", "オ", "オッド", "オード",
    "オーグ", "オルン", "オックス", "オキシー", "ペイ", "プル",
    "プルー", "ポ", "ポット", "プロック", "リ", "レー",
    "ロブ", "リー", "ロ", "ログ", "ロク", "ロル",
    "サ", "サン", "サット", "セフ", "ゼー", "シュ",
    "スキ", "スネイ", "スネ", "スニック", "スノ", "ソ",
    "ソル", "スリ", "スタ", "サン", "タ", "タブ",
    "テム", "ザー", "ティ", "トックス", "トロール", "チュー",
    "ターズ", "ウ", "ウルク", "ウム", "ウン", "ウニ",
    "アー", "ヴァル", "ヴィヴ", "ヴライ", "ヴォム", "ワー",
    "ウェド", "ワーグ", "ウェックス", "ホン", "ウン", "クソー",
    "イ", "ヨット", "ユ", "ザント", "ゼブ", "ジム",
    "ゾック", "ゾン", "ズム"
};
static char ScrollJa[MAXSCROLLS][128];

typedef struct {
    char	*st_name;
    int		st_value;
} STONE;

static STONE Stones[] = {
    { "agate",		 25},
    { "alexandrite",	 40},
    { "amethyst",	 50},
    { "carnelian",	 40},
    { "diamond",	300},
    { "emerald",	300},
    { "germanium",	225},
    { "granite",	  5},
    { "garnet",		 50},
    { "jade",		150},
    { "kryptonite",	300},
    { "lapis lazuli",	 50},
    { "moonstone",	 50},
    { "obsidian",	 15},
    { "onyx",		 60},
    { "opal",		200},
    { "pearl",		220},
    { "peridot",	 63},
    { "ruby",		350},
    { "sapphire",	285},
    { "stibotantalite",	200},
    { "tiger eye",	 50},
    { "topaz",		 60},
    { "turquoise",	 70},
    { "taaffeite",	300},
    { "zircon",		 80},
};

static char *StonesJa[] = {
    "めのう", "アレキサンドライト", "紫水晶", "カーネリアン",
    "ダイヤ", "エメラルド", "ゲルマニウム", "御影石",
    "ざくろ石", "ひすい", "クリプトナイト", "るり",
    "月長石", "黒曜石", "オニキス", "オパール",
    "真珠", "ペリドット", "ルビー", "サファイア",
    "安タンタル石", "虎目石", "トパーズ", "トルコ石",
    "ターフェアイト", "ジルコン"
};

#define NSTONES (sizeof Stones / sizeof (STONE))

static char *Wood[] = {
    "avocado wood",
    "balsa",
    "bamboo",
    "banyan",
    "birch",
    "cedar",
    "cherry",
    "cinnibar",
    "cypress",
    "dogwood",
    "driftwood",
    "ebony",
    "elm",
    "eucalyptus",
    "fall",
    "hemlock",
    "holly",
    "ironwood",
    "kukui wood",
    "mahogany",
    "manzanita",
    "maple",
    "oaken",
    "persimmon wood",
    "pecan",
    "pine",
    "poplar",
    "redwood",
    "rosewood",
    "spruce",
    "teak",
    "walnut",
    "zebrawood",
};

static char *WoodJa[] = {
    "アボカド", "バルサ", "竹", "バニヤン",
    "白樺", "杉", "桜", "辰砂",
    "糸杉", "ハナミズキ", "流木", "黒檀",
    "楡", "ユーカリ", "堕落", "ツガ",
    "ヒイラギ", "鉄樹", "ククイノキ", "マホガニー",
    "マンザニータ", "楓", "樫", "柿",
    "ピーカン", "松", "ポプラ", "アメリカ杉",
    "紫檀", "トウヒ", "チーク", "胡桃",
    "ゼブラウッド"
};

#define NWOOD (sizeof Wood / sizeof (char *))

static char *Metal[] = {
    "aluminum",
    "beryllium",
    "bone",
    "brass",
    "bronze",
    "copper",
    "electrum",
    "gold",
    "iron",
    "lead",
    "magnesium",
    "mercury",
    "nickel",
    "pewter",
    "platinum",
    "steel",
    "silver",
    "silicon",
    "tin",
    "titanium",
    "tungsten",
    "zinc",
};

static char *MetalJa[] = {
    "アルミニウム", "ベリリウム", "骨", "真ちゅう",
    "青銅", "銅", "琥珀金", "金",
    "鉄", "鉛", "マグネシウム", "水銀",
    "ニッケル", "ピューター", "プラチナ", "鋼鉄",
    "銀", "シリコン", "すず", "チタン",
    "タングステン", "亜鉛"
};

#define NMETAL (sizeof Metal / sizeof (char *))

#define MAX3(a,b,c)	(a > b ? (a > c ? a : c) : (b > c ? b : c))

static bool Used[MAX3(NCOLORS, NSTONES, NWOOD)];

/*
 * init_colors:
 *	Initialize the potion color scheme for this time
 */
init_colors()
{
    register int i, j;

    bzero(Used, sizeof Used);
    for (i = 0; i < MAXPOTIONS; i++)
    {
	do
	    j = rnd(NCOLORS);
	until (!Used[j]);
	Used[j] = TRUE;
	P_colors[i] = Rainbow[j];
    }
}

/*
 * init_names:
 *	Generate the names of the various scrolls
 */
#define MAXNAME	40	/* Max number of characters in a name */

init_names()
{
    register int nsyl;
    register char *cp, *sp;
    register int i, nwords;
    int sid, width, jp_full, j, suffix;
    char *jp;

    for (i = 0; i < MAXSCROLLS; i++)
    {
	cp = Prbuf;
        jp = ScrollJa[i];
        *jp = 0;
        width = jp_full = 0;
	nwords = rnd(4) + 2;
	while (nwords--)
	{
	    for (nsyl = rnd(3) + 1; nsyl; nsyl--)
	    {
		sid = rnd((sizeof Sylls) / (sizeof (char *)));
                sp = Sylls[sid];
		if (&cp[strlen(sp)] > &Prbuf[MAXNAME])
		    break;
		/* Use the same accepted syllables and RNG draws. The
                 * shorter Japanese display does not affect the English loop. */
                int cells = jrogue_text_width(SyllsJa[sid]);
                if (!jp_full && width + cells <= 27) {
                    strcpy(jp, SyllsJa[sid]);
                    jp += strlen(jp);
                    width += cells;
                } else jp_full = 1;
                while (*sp)
		    *cp++ = *sp++;
	    }
	    *cp++ = ' ';
            if (!jp_full && width < 27) { *jp++ = ' '; *jp = 0; ++width; }
	    if (nsyl)
		break;
	}
	*--cp = '\0';
	S_names[i] = (char *) malloc((unsigned) strlen(Prbuf)+1);
	strcpy(S_names[i], Prbuf);
        if (jp > ScrollJa[i] && jp[-1] == ' ') --jp;
        *jp = 0;
        /* Reserve up to three cells for a rare duplicate visible title. */
        for (suffix = 2, j = 0; j < i;) {
            if (!strcmp(ScrollJa[i], ScrollJa[j])) {
                snprintf(jp, sizeof ScrollJa[i] - (jp - ScrollJa[i]), "-%d", suffix++);
                j = 0;
            } else ++j;
        }
    }
}

/*
 * init_stones:
 *	Initialize the ring stone setting scheme for this time
 */
init_stones()
{
    register int i, j;

    bzero(Used, sizeof Used);
    for (i = 0; i < MAXRINGS; i++)
    {
	do
	    j = rnd(NSTONES);
	until (!Used[j]);
	Used[j] = TRUE;
	R_stones[i] = Stones[j].st_name;
	Ring_info[i].oi_worth += Stones[j].st_value;
    }
}

/*
 * init_materials:
 *	Initialize the construction materials for wands and staffs
 */
init_materials()
{
    register int i, j;
    register char *str;
    static bool metused[NMETAL];

    bzero(Used, sizeof Used);
    bzero(metused, sizeof metused);
    for (i = 0; i < MAXSTICKS; i++)
    {
	for (;;)
	    if (rnd(2) == 0)
	    {
		j = rnd(NMETAL);
		if (!metused[j])
		{
		    Ws_type[i] = "wand";
		    str = Metal[j];
		    metused[j] = TRUE;
		    break;
		}
	    }
	    else
	    {
		j = rnd(NWOOD);
		if (!Used[j])
		{
		    Ws_type[i] = "staff";
		    str = Wood[j];
		    Used[j] = TRUE;
		    break;
		}
	    }
	Ws_made[i] = str;
    }
}

#ifdef MASTER
#define	NT	NUMTHINGS, "things"
#define	MP	MAXPOTIONS, "potions"
#define	MS	MAXSCROLLS, "scrolls"
#define	MR	MAXRINGS, "rings"
#define	MWS	MAXSTICKS, "sticks"
#define	MW	MAXWEAPONS, "weapons"
#define	MA	MAXARMORS, "armor"
#else
#define	NT	NUMTHINGS
#define	MP	MAXPOTIONS
#define	MS	MAXSCROLLS
#define	MR	MAXRINGS
#define	MWS	MAXSTICKS
#define	MW	MAXWEAPONS
#define	MA	MAXARMORS
#endif

/*
 * init_probs:
 *	Initialize the probabilities for the various items
 */
init_probs()
{
    sumprobs(Things, NT);
    sumprobs(Pot_info, MP);
    sumprobs(Scr_info, MS);
    sumprobs(Ring_info, MR);
    sumprobs(Ws_info, MWS);
    sumprobs(Weap_info, MW);
    sumprobs(Arm_info, MA);
}

/*
 * sumprobs:
 *	Sum up the probabilities for items appearing
 */
sumprobs(info, bound
#ifdef MASTER
    , name
#endif
)
register struct obj_info *info;
int bound;
#ifdef MASTER
char *name;
#endif
{
    register struct obj_info *endp;

    endp = info + bound;
    while (++info < endp)
	info->oi_prob += (info - 1)->oi_prob;
#ifdef MASTER
    badcheck(name, info - bound, bound);
#endif
}

#ifdef MASTER
/*
 * badcheck:
 *	Check to see if a series of probabilities sums to 100
 */
badcheck(name, info, bound)
char *name;
struct obj_info *info;
int bound;
{
    register struct obj_info *end;
    register int ch;

    if (info[bound - 1].oi_prob == 100)
	return;
    printf("\nBad percentages for %s (bound = %d):\n", name, bound);
    for (end = &info[bound]; info < end; info++)
	printf("%3d%% %s\n", info->oi_prob, info->oi_name);
    printf("[hit RETURN to continue]");
    fflush(stdout);
    while ((ch = getchar()) != '\n' && ch != EOF)
	continue;
}
#endif

/*
 * pick_color:
 *	If he is halucinating, pick a random color name and return it,
 *	otherwise return the given color.
 */
char *
pick_color(col)
char *col;
{
    if (!on(Player, ISHALU)) return col;
    return (Jec_ja ? RainbowJa : Rainbow)[rnd(NCOLORS)];
}


char *
jec_material(int type, int which)
{
    size_t i;
    char *name;
    if (type == SCROLL) return JSTR(ScrollJa[which], S_names[which]);
    if (type == POTION) {
        name = P_colors[which];
        if (Jec_ja)
            for (i = 0; i < NCOLORS; ++i)
                if (name == Rainbow[i]) return RainbowJa[i];
        return name;
    }
    if (type == RING) {
        name = R_stones[which];
        if (Jec_ja)
            for (i = 0; i < NSTONES; ++i)
                if (name == Stones[i].st_name) return StonesJa[i];
        return name;
    }
    name = Ws_made[which];
    if (Jec_ja) {
        if (!strcmp(Ws_type[which], "staff")) {
            for (i = 0; i < NWOOD; ++i)
                if (name == Wood[i]) return WoodJa[i];
        } else {
            for (i = 0; i < NMETAL; ++i)
                if (name == Metal[i]) return MetalJa[i];
        }
    }
    return name;
}
