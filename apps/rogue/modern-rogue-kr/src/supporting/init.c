/*
 * global variable initializaton
 *
 * @(#)init.c	4.31 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <curses.h>
#include <ctype.h>
#include <string.h>
#include "core/rogue.h"

/*
 * init_player:
 *	Roll her up
 */
void
init_player()
{
    register THING *obj;

    pstats = max_stats;
    food_left = HUNGERTIME;
    /*
     * Give him some food
     */
    obj = new_item();
    obj->o_type = FOOD;
    obj->o_count = 1;
    add_pack(obj, TRUE);
    /*
     * And his suit of armor
     */
    obj = new_item();
    obj->o_type = ARMOR;
    obj->o_which = RING_MAIL;
    obj->o_arm = a_class[RING_MAIL] - 1;
    obj->o_flags |= ISKNOW;
    obj->o_count = 1;
    cur_armor = obj;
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
    cur_weapon = obj;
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

char *rainbow[] = {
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

#define NCOLORS (sizeof rainbow / sizeof (char *))
int cNCOLORS = NCOLORS;

static const struct scroll_syllable { const char *roman, *korean; } sylls[] = {
    {"a", "아"}, {"ab", "압"}, {"ag", "아그"}, {"aks", "악스"},
    {"ala", "알라"}, {"an", "안"}, {"app", "앱"}, {"arg", "아르그"},
    {"arze", "아르제"}, {"ash", "애시"}, {"bek", "베크"}, {"bie", "비에"},
    {"bit", "비트"}, {"bjor", "뵤르"}, {"blu", "블루"}, {"bot", "보트"},
    {"bu", "부"}, {"byt", "비트"}, {"comp", "콤프"}, {"con", "콘"},
    {"cos", "코스"}, {"cre", "크레"}, {"dalf", "달프"}, {"dan", "단"},
    {"den", "덴"}, {"do", "도"}, {"e", "에"}, {"eep", "이프"},
    {"el", "엘"}, {"eng", "엥"}, {"er", "에르"}, {"ere", "에레"},
    {"erk", "에르크"}, {"esh", "에시"}, {"evs", "에브스"}, {"fa", "파"},
    {"fid", "피드"}, {"fri", "프리"}, {"fu", "푸"}, {"gan", "간"},
    {"gar", "가르"}, {"glen", "글렌"}, {"gop", "고프"}, {"gre", "그레"},
    {"ha", "하"}, {"hyd", "히드"}, {"i", "이"}, {"ing", "잉"},
    {"ip", "입"}, {"ish", "이시"}, {"it", "이트"}, {"ite", "이테"},
    {"iv", "이브"}, {"jo", "조"}, {"kho", "코"}, {"kli", "클리"},
    {"klis", "클리스"}, {"la", "라"}, {"lech", "레크"}, {"mar", "마르"},
    {"me", "메"}, {"mi", "미"}, {"mic", "미크"}, {"mik", "믹"},
    {"mon", "몬"}, {"mung", "뭉"}, {"mur", "무르"}, {"nej", "네이"},
    {"nelg", "넬그"}, {"nep", "네프"}, {"ner", "네르"}, {"nes", "네스"},
    {"nes", "네스"}, {"nih", "니"}, {"nin", "닌"}, {"o", "오"},
    {"od", "오드"}, {"ood", "우드"}, {"org", "오르그"}, {"orn", "오른"},
    {"ox", "옥스"}, {"oxy", "옥시"}, {"pay", "페이"}, {"ple", "플레"},
    {"plu", "플루"}, {"po", "포"}, {"pot", "포트"}, {"prok", "프로크"},
    {"re", "레"}, {"rea", "레아"}, {"rhov", "로브"}, {"ri", "리"},
    {"ro", "로"}, {"rog", "로그"}, {"rok", "로크"}, {"rol", "롤"},
    {"sa", "사"}, {"san", "산"}, {"sat", "사트"}, {"sef", "세프"},
    {"seh", "세"}, {"shu", "슈"}, {"ski", "스키"}, {"sna", "스나"},
    {"sne", "스네"}, {"snik", "스니크"}, {"sno", "스노"}, {"so", "소"},
    {"sol", "솔"}, {"sri", "스리"}, {"sta", "스타"}, {"sun", "순"},
    {"ta", "타"}, {"tab", "타브"}, {"tem", "템"}, {"ther", "테르"},
    {"ti", "티"}, {"tox", "톡스"}, {"trol", "트롤"}, {"tue", "투에"},
    {"turs", "투르스"}, {"u", "우"}, {"ulk", "울크"}, {"um", "움"},
    {"un", "운"}, {"uni", "우니"}, {"ur", "우르"}, {"val", "발"},
    {"viv", "비브"}, {"vly", "블리"}, {"vom", "봄"}, {"wah", "와"},
    {"wed", "웨드"}, {"werg", "웨르그"}, {"wex", "웩스"}, {"whon", "혼"},
    {"wun", "운"}, {"xo", "조"}, {"y", "이"}, {"yot", "요트"},
    {"yu", "유"}, {"zant", "잔트"}, {"zeb", "제브"}, {"zim", "짐"},
    {"zok", "조크"}, {"zon", "존"}, {"zum", "줌"},
};

STONE stones[] = {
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
    { "zircon",	 	 80},
};

#define NSTONES (sizeof stones / sizeof (STONE))
int cNSTONES = NSTONES;

char *wood[] = {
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

#define NWOOD (sizeof wood / sizeof (char *))
int cNWOOD = NWOOD;

char *metal[] = {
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

#define NMETAL (sizeof metal / sizeof (char *))
int cNMETAL = NMETAL;
#define MAX3(a,b,c)	(a > b ? (a > c ? a : c) : (b > c ? b : c))

static bool used[MAX3(NCOLORS, NSTONES, NWOOD)];

/*
 * init_colors:
 *	Initialize the potion color scheme for this time
 */
void
init_colors()
{
    register int i, j;

    for (i = 0; i < NCOLORS; i++)
	used[i] = FALSE;
    for (i = 0; i < MAXPOTIONS; i++)
    {
	do
	    j = rnd(NCOLORS);
	until (!used[j]);
	used[j] = TRUE;
	p_colors[i] = rainbow[j];
    }
}

/*
 * init_names:
 *	Generate the names of the various scrolls
 */
#define MAXNAME	40	/* Max number of characters in a name */

const char *scroll_title(int which, char localized[MAXSTR])
{
    const char *title = s_names[which];
    if (!title || lang_current() != LANG_KO)
        return title ? title : "";

    /* 저장된 음절의 로마자 표기에서 현재 언어의 제목을 구성한다. */
    size_t used = 0;
    for (const char *word = title; *word;) {
        if (*word == ' ') {
            if (used == MAXSTR - 1)
                return title;
            localized[used++] = *word++;
            continue;
        }
        const char *end = strchr(word, ' ');
        size_t length = end ? (size_t)(end - word) : strlen(word);
        if (length > MAXNAME)
            return title;
        const struct scroll_syllable *matches[MAXNAME] = {0};
        size_t spans[MAXNAME];
        for (size_t start = length; start-- > 0;) {
            size_t longest = 0;
            for (size_t i = 0; i < sizeof sylls / sizeof *sylls; ++i) {
                size_t span = strlen(sylls[i].roman);
                size_t next = start + span;
                if (span > longest && next <= length && (next == length || matches[next]) &&
                    memcmp(word + start, sylls[i].roman, span) == 0) {
                    matches[start] = &sylls[i];
                    spans[start] = longest = span;
                }
            }
        }
        if (!matches[0])
            return title;
        for (size_t start = 0; start < length; start += spans[start]) {
            const char *syllable = matches[start]->korean;
            size_t bytes = strlen(syllable);
            if (bytes >= MAXSTR - used)
                return title;
            memcpy(localized + used, syllable, bytes);
            used += bytes;
        }
        word += length;
    }
    localized[used] = '\0';
    return localized;
}

void
init_names()
{
    register int nsyl;
    register char *cp;
    const char *sp;
    register int i, nwords;

    for (i = 0; i < MAXSCROLLS; i++)
    {
	cp = prbuf;
	nwords = rnd(3) + 2;
	while (nwords--)
	{
	    nsyl = rnd(3) + 1;
	    while (nsyl--)
	    {
		sp = sylls[rnd(sizeof sylls / sizeof *sylls)].roman;
		if (&cp[strlen(sp)] > &prbuf[MAXNAME])
			break;
		while (*sp)
		    *cp++ = *sp++;
	    }
	    *cp++ = ' ';
	}
	*--cp = '\0';
	s_names[i] = (char *) malloc((unsigned) strlen(prbuf)+1);
	strcpy(s_names[i], prbuf);
    }
}

/*
 * init_stones:
 *	Initialize the ring stone setting scheme for this time
 */
void
init_stones()
{
    register int i, j;

    for (i = 0; i < NSTONES; i++)
	used[i] = FALSE;
    for (i = 0; i < MAXRINGS; i++)
    {
	do
	    j = rnd(NSTONES);
	until (!used[j]);
	used[j] = TRUE;
	r_stones[i] = stones[j].st_name;
	ring_info[i].oi_worth += stones[j].st_value;
    }
}

/*
 * init_materials:
 *	Initialize the construction materials for wands and staffs
 */
void
init_materials()
{
    register int i, j;
    register char *str;
    static bool metused[NMETAL];

    for (i = 0; i < NWOOD; i++)
	used[i] = FALSE;
    for (i = 0; i < NMETAL; i++)
	metused[i] = FALSE;
    for (i = 0; i < MAXSTICKS; i++)
    {
	for (;;)
	    if (rnd(2) == 0)
	    {
		j = rnd(NMETAL);
		if (!metused[j])
		{
		    ws_type[i] = "wand";
		    str = metal[j];
		    metused[j] = TRUE;
		    break;
		}
	    }
	    else
	    {
		j = rnd(NWOOD);
		if (!used[j])
		{
		    ws_type[i] = "staff";
		    str = wood[j];
		    used[j] = TRUE;
		    break;
		}
	    }
	ws_made[i] = str;
    }
}

#ifdef MASTER
# define	NT	NUMTHINGS, "things"
# define	MP	MAXPOTIONS, "potions"
# define	MS	MAXSCROLLS, "scrolls"
# define	MR	MAXRINGS, "rings"
# define	MWS	MAXSTICKS, "sticks"
# define	MW	MAXWEAPONS, "weapons"
# define	MA	MAXARMORS, "armor"
#else
# define	NT	NUMTHINGS
# define	MP	MAXPOTIONS
# define	MS	MAXSCROLLS
# define	MR	MAXRINGS
# define	MWS	MAXSTICKS
# define	MW	MAXWEAPONS
# define	MA	MAXARMORS
#endif

/*
 * sumprobs:
 *	Sum up the probabilities for items appearing
 */
void
sumprobs(struct obj_info *info, int bound
#ifdef MASTER
	, char *name
#endif
)
{
#ifdef MASTER
	struct obj_info *start = info;
#endif
    struct obj_info *endp;

    endp = info + bound;
    while (++info < endp)
	info->oi_prob += (info - 1)->oi_prob;
#ifdef MASTER
    badcheck(name, start, bound);
#endif
}

/*
 * init_probs:
 *	Initialize the probabilities for the various items
 */
void
init_probs()
{
    sumprobs(things, NT);
    sumprobs(pot_info, MP);
    sumprobs(scr_info, MS);
    sumprobs(ring_info, MR);
    sumprobs(ws_info, MWS);
    sumprobs(weap_info, MW);
    sumprobs(arm_info, MA);
}

#ifdef MASTER
/*
 * badcheck:
 *	Check to see if a series of probabilities sums to 100
 */
void
badcheck(char *name, struct obj_info *info, int bound)
{
    register struct obj_info *end;

    if (info[bound - 1].oi_prob == 100)
	return;
    printf(lang_text(TXT_PROBABILITY_DEBUG), name, bound);
    for (end = &info[bound]; info < end; info++)
	printf("%3d%% %s\n", info->oi_prob, lang_text(info->oi_name));
    printf(lang_text(TXT_DEBUG_CONTINUE));
    fflush(stdout);
    while (getchar() != '\n')
	continue;
}
#endif

/*
 * pick_color:
 *	If he is halucinating, pick a random color name and return it,
 *	otherwise return the given color.
 */
const char *
pick_color(const char *color)
{
    return lang_material(on(player, ISHALU) ? rainbow[rnd(NCOLORS)] : color);
}
