/*
 * global variable initializaton
 *
 * @(#)extern.c	4.82 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE.TXT for full copyright and licensing information.
 */

#include <stdlib.h>
#include <string.h>
#include <curses.h>
#include "core/rogue.h"

bool after;				/* True if we want after daemons */
bool again;				/* Repeating the last command */
int  noscore;				/* Was a wizard sometime */
bool seenstairs;			/* Have seen the stairs (for lsd) */
bool amulet = FALSE;			/* He found the amulet */
bool door_stop = FALSE;			/* Stop running when we pass a door */
bool fight_flush = FALSE;		/* True if toilet input */
bool firstmove = FALSE;			/* First move after setting door_stop */
bool got_ltc = FALSE;			/* We have gotten the local tty chars */
bool has_hit = FALSE;			/* Has a "hit" message pending in msg */
bool in_shell = FALSE;			/* True if executing a shell */
bool inv_describe = TRUE;		/* Say which way items are being used */
bool jump = FALSE;			/* Show running as series of jumps */
bool kamikaze = FALSE;			/* to_death really to DEATH */
bool lower_msg = FALSE;			/* Messages should start w/lower case */
bool move_on = FALSE;			/* Next move shouldn't pick up items */
bool passgo = FALSE;			/* Follow passages */
bool playing = TRUE;			/* True until he quits */
bool q_comm = FALSE;			/* Are we executing a 'Q' command? */
bool running = FALSE;			/* True if player is running */
bool save_msg = TRUE;			/* Remember last msg */
bool see_floor = TRUE;			/* Show the lamp illuminated floor */
bool stat_msg = FALSE;			/* Should status() print as a msg() */
bool terse = FALSE;			/* True if we should be short */
bool to_death = FALSE;			/* Fighting is to the death! */
bool tombstone = TRUE;			/* Print out tombstone at end */
#ifdef MASTER
int wizard = FALSE;			/* True if allows wizard commands */
#endif
bool pack_used[26] = {			/* Is the character used in the pack? */
    FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE,
    FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE,
    FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, FALSE
};

char dir_ch;				/* Direction from last get_dir() call */
char file_name[MAXSTR];			/* Save file name */
char huh[MAXSTR];			/* The last message printed */
char *p_colors[MAXPOTIONS];		/* Colors of the potions */
char prbuf[2*MAXSTR];			/* buffer for sprintfs */
char *r_stones[MAXRINGS];		/* Stone settings of the rings */
char runch;				/* Direction player is running */
char *s_names[MAXSCROLLS];		/* Names of the scrolls */
char take;				/* Thing she is taking */
char whoami[MAXSTR];			/* Name of player */
char *ws_made[MAXSTICKS];		/* What sticks are made of */
char *ws_type[MAXSTICKS];		/* Is it a wand or a staff */
int  orig_dsusp;			/* Original dsusp char */
#define DEFAULT_FRUIT "slime-mold"
char fruit[MAXSTR] = DEFAULT_FRUIT;
char home[MAXSTR] = { '\0' };		/* User's home directory */
char *inv_t_name[] = {
	"Overwrite",
	"Slow",
	"Clear"
};
char l_last_comm = '\0';		/* Last last_comm */
char l_last_dir = '\0';			/* Last last_dir */
char last_comm = '\0';			/* Last command typed */
char last_dir = '\0';			/* Last direction given */
const RogueText tr_name[] = {			/* Names of the traps */
	TXT_TRAP_DOOR_NAME,
	TXT_TRAP_ARROW_NAME,
	TXT_TRAP_GAS_NAME,
	TXT_TRAP_BEAR_NAME,
	TXT_TRAP_TELEPORT_NAME,
	TXT_TRAP_DART_NAME,
	TXT_TRAP_RUST_NAME,
        TXT_TRAP_MYSTERIOUS_NAME
};


int n_objs;				/* # items listed in inventory() call */
int ntraps;				/* Number of traps on this level */
int hungry_state = 0;			/* How hungry is he */
int inpack = 0;				/* Number of things in pack */
int inv_type = 0;			/* Type of inventory to use */
int level = 1;				/* What level she is on */
int max_hit;				/* Max damage done to her in to_death */
int max_level;				/* Deepest player has gone */
int mpos = 0;				/* Where cursor is on top line */
int no_food = 0;			/* Number of levels without food */
int a_class[MAXARMORS] = {		/* Armor class for each armor type */
	8,	/* LEATHER */
	7,	/* RING_MAIL */
	7,	/* STUDDED_LEATHER */
	6,	/* SCALE_MAIL */
	5,	/* CHAIN_MAIL */
	4,	/* SPLINT_MAIL */
	4,	/* BANDED_MAIL */
	3,	/* PLATE_MAIL */
};

int count = 0;				/* Number of times to repeat command */
FILE *scoreboard = NULL;	/* File descriptor for score file */
int food_left;				/* Amount of food in hero's stomach */
int lastscore = -1;			/* Score before this turn */
int no_command = 0;			/* Number of turns asleep */
int no_move = 0;			/* Number of turns held in place */
int purse = 0;				/* How much gold he has */
int quiet = 0;				/* Number of quiet turns */
int vf_hit = 0;				/* Number of time flytrap has hit */

int dnum;				/* Dungeon number */
int seed;				/* Random number seed */
int e_levels[] = {
        10L,
	20L,
	40L,
	80L,
       160L,
       320L,
       640L,
      1300L,
      2600L,
      5200L,
     13000L,
     26000L,
     50000L,
    100000L,
    200000L,
    400000L,
    800000L,
   2000000L,
   4000000L,
   8000000L,
	 0L
};

coord delta;				/* Change indicated to get_dir() */
coord oldpos;				/* Position before last look() call */
coord stairs;				/* Location of staircase */


THING *cur_armor;			/* What he is wearing */
THING *cur_ring[2];			/* Which rings are being worn */
THING *cur_weapon;			/* Which weapon he is weilding */
THING *l_last_pick = NULL;		/* Last last_pick */
THING *last_pick = NULL;		/* Last object picked in get_item() */
THING *lvl_obj = NULL;			/* List of objects on this level */
THING *mlist = NULL;			/* List of monsters on the level */
THING player;				/* His stats */
					/* restart of game */

WINDOW *hw = NULL;			/* used as a scratch window */

#define INIT_STATS { 16, 0, 1, 10, 12, "1x4", 12 }

struct stats max_stats = INIT_STATS;	/* The maximum for the player */

struct room *oldrp;			/* Roomin(&oldpos) */
struct room rooms[MAXROOMS];		/* One for each room -- A level */
struct room passages[MAXPASS] =		/* One for each passage */
{
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} },
    { {0, 0}, {0, 0}, {0, 0}, 0, ISGONE|ISDARK, 0, {{0,0}} }
};

#define ___ 1
#define XX 10
struct monster monsters[26] =
    {
/* Name		 CARRY	FLAG    str, exp, lvl, amr, hpt, dmg */
{ "aquator",	   0,	ISMEAN,	{ XX, 20,   5,   2, ___, "0x0/0x0" } },
{ "bat",	   0,	ISFLY,	{ XX,  1,   1,   3, ___, "1x2" } },
{ "centaur",	  15,	0,	{ XX, 17,   4,   4, ___, "1x2/1x5/1x5" } },
{ "dragon",	 100,	ISMEAN,	{ XX,5000, 10,  -1, ___, "1x8/1x8/3x10" } },
{ "emu",	   0,	ISMEAN,	{ XX,  2,   1,   7, ___, "1x2" } },
{ "venus flytrap", 0,	ISMEAN,	{ XX, 80,   8,   3, ___, "%%%x0" } },
	/* NOTE: the damage is %%% so that xstr won't merge this */
	/* string with others, since it is written on in the program */
{ "griffin",	  20,	ISMEAN|ISFLY|ISREGEN, { XX,2000, 13,   2, ___, "4x3/3x5" } },
{ "hobgoblin",	   0,	ISMEAN,	{ XX,  3,   1,   5, ___, "1x8" } },
{ "ice monster",   0,	0,	{ XX,  5,   1,   9, ___, "0x0" } },
{ "jabberwock",   70,	0,	{ XX,3000, 15,   6, ___, "2x12/2x4" } },
{ "kestrel",	   0,	ISMEAN|ISFLY,	{ XX,  1,   1,   7, ___, "1x4" } },
{ "leprechaun",	   0,	0,	{ XX, 10,   3,   8, ___, "1x1" } },
{ "medusa",	  40,	ISMEAN,	{ XX,200,   8,   2, ___, "3x4/3x4/2x5" } },
{ "nymph",	 100,	0,	{ XX, 37,   3,   9, ___, "0x0" } },
{ "orc",	  15,	ISGREED,{ XX,  5,   1,   6, ___, "1x8" } },
{ "phantom",	   0,	ISINVIS,{ XX,120,   8,   3, ___, "4x4" } },
{ "quagga",	   0,	ISMEAN,	{ XX, 15,   3,   3, ___, "1x5/1x5" } },
{ "rattlesnake",   0,	ISMEAN,	{ XX,  9,   2,   3, ___, "1x6" } },
{ "snake",	   0,	ISMEAN,	{ XX,  2,   1,   5, ___, "1x3" } },
{ "troll",	  50,	ISREGEN|ISMEAN,{ XX, 120, 6, 4, ___, "1x8/1x8/2x6" } },
{ "black unicorn", 0,	ISMEAN,	{ XX,190,   7,  -2, ___, "1x9/1x9/2x9" } },
{ "vampire",	  20,	ISREGEN|ISMEAN,{ XX,350,   8,   1, ___, "1x10" } },
{ "wraith",	   0,	0,	{ XX, 55,   5,   4, ___, "1x6" } },
{ "xeroc",	  30,	0,	{ XX,100,   7,   7, ___, "4x4" } },
{ "yeti",	  30,	0,	{ XX, 50,   4,   6, ___, "1x6/1x6" } },
{ "zombie",	   0,	ISMEAN,	{ XX,  6,   2,   8, ___, "1x8" } }
    };
const char *monster_name(int type)
{
    static const RogueText names[] = {
    TXT_MON_AQUATOR, TXT_MON_BAT, TXT_MON_CENTAUR, TXT_MON_DRAGON, TXT_MON_EMU,
    TXT_MON_FLYTRAP, TXT_MON_GRIFFIN, TXT_MON_HOBGOBLIN, TXT_MON_ICE_MONSTER, TXT_MON_JABBERWOCK,
    TXT_MON_KESTREL, TXT_MON_LEPRECHAUN, TXT_MON_MEDUSA, TXT_MON_NYMPH, TXT_MON_ORC,
    TXT_MON_PHANTOM, TXT_MON_QUAGGA, TXT_MON_RATTLESNAKE, TXT_MON_SNAKE, TXT_MON_TROLL,
    TXT_MON_BLACK_UNICORN, TXT_MON_VAMPIRE, TXT_MON_WRAITH, TXT_MON_XEROC, TXT_MON_YETI,
    TXT_MON_ZOMBIE,
    };
    return lang_text(names[type - MONSTER_AQUATOR]);
}

#undef ___
#undef XX

struct obj_info things[NUMTHINGS] = {
    { 0,			26 },	/* potion */
    { 0,			36 },	/* scroll */
    { 0,			16 },	/* food */
    { 0,			 7 },	/* weapon */
    { 0,			 7 },	/* armor */
    { 0,			 4 },	/* ring */
    { 0,			 4 },	/* stick */
};

struct obj_info arm_info[MAXARMORS] = {
    { TXT_ARMOR_LEATHER,		 20,	 20, NULL, FALSE },
    { TXT_ARMOR_RING_MAIL,		 15,	 25, NULL, FALSE },
    { TXT_ARMOR_STUDDED,	 15,	 20, NULL, FALSE },
    { TXT_ARMOR_SCALE,		 13,	 30, NULL, FALSE },
    { TXT_ARMOR_CHAIN,		 12,	 75, NULL, FALSE },
    { TXT_ARMOR_SPLINT,		 10,	 80, NULL, FALSE },
    { TXT_ARMOR_BANDED,		 10,	 90, NULL, FALSE },
    { TXT_ARMOR_PLATE,		  5,	150, NULL, FALSE },
};
struct obj_info pot_info[MAXPOTIONS] = {
    { TXT_EFFECT_CONFUSION,		 7,   5, NULL, FALSE },
    { TXT_EFFECT_HALLUCINATION,		 8,   5, NULL, FALSE },
    { TXT_EFFECT_POISON,			 8,   5, NULL, FALSE },
    { TXT_EFFECT_GAIN_STRENGTH,		13, 150, NULL, FALSE },
    { TXT_EFFECT_SEE_INVISIBLE,		 3, 100, NULL, FALSE },
    { TXT_EFFECT_HEALING,		13, 130, NULL, FALSE },
    { TXT_EFFECT_DETECT_MONSTERS,	 6, 130, NULL, FALSE },
    { TXT_EFFECT_DETECT_MAGIC,	 6, 105, NULL, FALSE },
    { TXT_EFFECT_RAISE_LEVEL,		 2, 250, NULL, FALSE },
    { TXT_EFFECT_EXTRA_HEALING,		 5, 200, NULL, FALSE },
    { TXT_EFFECT_HASTE,		 5, 190, NULL, FALSE },
    { TXT_EFFECT_RESTORE_STRENGTH,	13, 130, NULL, FALSE },
    { TXT_EFFECT_BLINDNESS,		 5,   5, NULL, FALSE },
    { TXT_EFFECT_LEVITATION,		 6,  75, NULL, FALSE },
};
struct obj_info ring_info[MAXRINGS] = {
    { TXT_EFFECT_PROTECTION,		 9, 400, NULL, FALSE },
    { TXT_EFFECT_ADD_STRENGTH,		 9, 400, NULL, FALSE },
    { TXT_EFFECT_SUSTAIN_STRENGTH,	 5, 280, NULL, FALSE },
    { TXT_EFFECT_SEARCHING,		10, 420, NULL, FALSE },
    { TXT_EFFECT_SEE_INVISIBLE,		10, 310, NULL, FALSE },
    { TXT_EFFECT_ADORNMENT,		 1,  10, NULL, FALSE },
    { TXT_EFFECT_AGGRAVATE,	10,  10, NULL, FALSE },
    { TXT_EFFECT_DEXTERITY,		 8, 440, NULL, FALSE },
    { TXT_EFFECT_ADD_DAMAGE,	 8, 400, NULL, FALSE },
    { TXT_EFFECT_REGENERATION,		 4, 460, NULL, FALSE },
    { TXT_EFFECT_SLOW_DIGESTION,		 9, 240, NULL, FALSE },
    { TXT_EFFECT_TELEPORTATION,		 5,  30, NULL, FALSE },
    { TXT_EFFECT_STEALTH,		 7, 470, NULL, FALSE },
    { TXT_EFFECT_SUSTAIN_ARMOR,		 5, 380, NULL, FALSE },
};
struct obj_info scr_info[MAXSCROLLS] = {
    { TXT_EFFECT_CONFUSE_MONSTERS,		 7, 140, NULL, FALSE },
    { TXT_EFFECT_MAPPING,			 4, 150, NULL, FALSE },
    { TXT_EFFECT_HOLD_MONSTERS,			 2, 180, NULL, FALSE },
    { TXT_EFFECT_SLEEP,				 3,   5, NULL, FALSE },
    { TXT_EFFECT_ENCHANT_ARMOR,			 7, 160, NULL, FALSE },
    { TXT_EFFECT_IDENTIFY_POTION,		10,  80, NULL, FALSE },
    { TXT_EFFECT_IDENTIFY_SCROLL,		10,  80, NULL, FALSE },
    { TXT_EFFECT_IDENTIFY_WEAPON,		 6,  80, NULL, FALSE },
    { TXT_EFFECT_IDENTIFY_ARMOR,		 	 7, 100, NULL, FALSE },
    { TXT_EFFECT_IDENTIFY_MAGIC_ITEM,	10, 115, NULL, FALSE },
    { TXT_EFFECT_SCARE_MONSTERS,			 3, 200, NULL, FALSE },
    { TXT_EFFECT_DETECT_FOOD,			 2,  60, NULL, FALSE },
    { TXT_EFFECT_TELEPORTATION,			 5, 165, NULL, FALSE },
    { TXT_EFFECT_ENCHANT_WEAPON,			 8, 150, NULL, FALSE },
    { TXT_EFFECT_SUMMON_MONSTERS,			 4,  75, NULL, FALSE },
    { TXT_EFFECT_REMOVE_CURSE,			 7, 105, NULL, FALSE },
    { TXT_EFFECT_AGGRAVATE,		 3,  20, NULL, FALSE },
    { TXT_EFFECT_PROTECT_ARMOR,			 2, 250, NULL, FALSE },
};
struct obj_info weap_info[MAXWEAPONS + 1] = {
    { TXT_WEAPON_MACE,				11,   8, NULL, FALSE },
    { TXT_WEAPON_LONG_SWORD,			11,  15, NULL, FALSE },
    { TXT_WEAPON_BOW,			12,  15, NULL, FALSE },
    { TXT_WEAPON_ARROW,				12,   1, NULL, FALSE },
    { TXT_WEAPON_DAGGER,				 8,   3, NULL, FALSE },
    { TXT_WEAPON_TWO_HANDED_SWORD,		10,  75, NULL, FALSE },
    { TXT_WEAPON_DART,				12,   2, NULL, FALSE },
    { TXT_WEAPON_SHURIKEN,			12,   5, NULL, FALSE },
    { TXT_WEAPON_SPEAR,				12,   5, NULL, FALSE },
    { TXT_NONE, 0 },	/* DO NOT REMOVE: fake entry for dragon's breath */
};
struct obj_info ws_info[MAXSTICKS] = {
    { TXT_EFFECT_LIGHT,			12, 250, NULL, FALSE },
    { TXT_EFFECT_INVISIBILITY,		 6,   5, NULL, FALSE },
    { TXT_EFFECT_LIGHTNING,		 3, 330, NULL, FALSE },
    { TXT_EFFECT_FIRE,			 3, 330, NULL, FALSE },
    { TXT_EFFECT_COLD,			 3, 330, NULL, FALSE },
    { TXT_EFFECT_POLYMORPH,		15, 310, NULL, FALSE },
    { TXT_EFFECT_MAGIC_MISSILE,		10, 170, NULL, FALSE },
    { TXT_EFFECT_HASTE_MONSTER,		10,   5, NULL, FALSE },
    { TXT_EFFECT_SLOW_MONSTER,		11, 350, NULL, FALSE },
    { TXT_EFFECT_DRAIN_LIFE,		 9, 300, NULL, FALSE },
    { TXT_EFFECT_NOTHING,		 1,   5, NULL, FALSE },
    { TXT_EFFECT_TELEPORT_AWAY,		 6, 340, NULL, FALSE },
    { TXT_EFFECT_TELEPORT_TO,		 6,  50, NULL, FALSE },
    { TXT_EFFECT_CANCELLATION,		 5, 280, NULL, FALSE },
};

const struct localized_help helpstr[] = {
    {'?',	TXT_TAB_HELP,				TRUE},
    {'/',	TXT_HELP_IDENTIFY,			TRUE},
    {'h',	TXT_HELP_LEFT,					TRUE},
    {'j',	TXT_HELP_DOWN,					TRUE},
    {'k',	TXT_HELP_UP,					TRUE},
    {'l',	TXT_HELP_RIGHT,					TRUE},
    {'y',	TXT_HELP_UP_LEFT,				TRUE},
    {'u',	TXT_HELP_UP_RIGHT,				TRUE},
    {'b',	TXT_HELP_DOWN_LEFT,				TRUE},
    {'n',	TXT_HELP_DOWN_RIGHT,				TRUE},
    {'H',	TXT_HELP_RUN_LEFT,				FALSE},
    {'J',	TXT_HELP_RUN_DOWN,				FALSE},
    {'K',	TXT_HELP_RUN_UP,				FALSE},
    {'L',	TXT_HELP_RUN_RIGHT,				FALSE},
    {'Y',	TXT_HELP_RUN_UP_LEFT,				FALSE},
    {'U',	TXT_HELP_RUN_UP_RIGHT,			FALSE},
    {'B',	TXT_HELP_RUN_DOWN_LEFT,			FALSE},
    {'N',	TXT_HELP_RUN_DOWN_RIGHT,			FALSE},
    {CTRL('H'),	TXT_HELP_APPROACH_LEFT,		FALSE},
    {CTRL('J'),	TXT_HELP_APPROACH_DOWN,		FALSE},
    {CTRL('K'),	TXT_HELP_APPROACH_UP,			FALSE},
    {CTRL('L'),	TXT_HELP_APPROACH_RIGHT,		FALSE},
    {CTRL('Y'),	TXT_HELP_APPROACH_UP_LEFT,		FALSE},
    {CTRL('U'),	TXT_HELP_APPROACH_UP_RIGHT,		FALSE},
    {CTRL('B'),	TXT_HELP_APPROACH_DOWN_LEFT,	FALSE},
    {CTRL('N'),	TXT_HELP_APPROACH_DOWN_RIGHT,	FALSE},
    {'\0',	TXT_HELP_SHIFT_MOVE,		TRUE},
    {'\0',	TXT_HELP_CTRL_MOVE,	TRUE},
    {'f',	TXT_HELP_FIGHT,	TRUE},
    {'t',	TXT_HELP_THROW,			TRUE},
    {'m',	TXT_HELP_MOVE_WITHOUT_PICKUP,		TRUE},
    {'z',	TXT_HELP_ZAP,		TRUE},
    {'?', TXT_CONTROLS_OPEN, TRUE},
    {'/', TXT_HELP_OPEN, TRUE},
    {'^',	TXT_HELP_INSPECT_TRAP,			TRUE},
    {'s',	TXT_HELP_SEARCH,		TRUE},
    {'>',	TXT_HELP_DESCEND,			TRUE},
    {'<',	TXT_HELP_ASCEND,			TRUE},
    {'.',	TXT_HELP_REST,			TRUE},
    {',',	TXT_HELP_PICK_UP,			TRUE},
    {'i',	TXT_TAB_INVENTORY,				TRUE},
    {'\0',	TXT_HELP_PANEL,				TRUE},
    {'I',	TXT_HELP_INSPECT_ITEM,			TRUE},
    {'q',	TXT_HELP_QUAFF,				TRUE},
    {'r',	TXT_HELP_READ_SCROLL,				TRUE},
    {'e',	TXT_HELP_EAT,				TRUE},
    {'w',	TXT_HELP_WIELD,			TRUE},
    {'W',	TXT_HELP_WEAR_ARMOR,				TRUE},
    {'T',	TXT_HELP_REMOVE_ARMOR,			TRUE},
    {'P',	TXT_HELP_PUT_ON_RING,				TRUE},
    {'R',	TXT_HELP_REMOVE_RING,				TRUE},
    {'d',	TXT_HELP_DROP,				TRUE},
    {'c',	TXT_HELP_NAME_ITEM,				TRUE},
    {'a',	TXT_CONTROLS_ATTACK,			TRUE},
    {';',	TXT_HELP_REPEAT,			TRUE},
    {')',	TXT_HELP_SHOW_WEAPON,			TRUE},
    {']',	TXT_HELP_SHOW_ARMOR,			TRUE},
    {'=',	TXT_HELP_SHOW_RINGS,			TRUE},
    {'@',	TXT_HELP_SHOW_STATS,			TRUE},
    {'D',	TXT_HELP_DISCOVERIES,		TRUE},
    {'o',	TXT_TAB_SETTINGS,			TRUE},
    {CTRL('R'),	TXT_HELP_REDRAW,				TRUE},
    {CTRL('P'),	TXT_HELP_LAST_MESSAGE,			TRUE},
    {ESCAPE,	TXT_HELP_CANCEL,			TRUE},
    {'S',	TXT_HELP_SAVE,				TRUE},
    {'Q',	TXT_GAME_TITLE,					TRUE},
    {'!',	TXT_HELP_SHELL,				TRUE},
    {'F',	TXT_HELP_FIGHT_TO_DEATH,		TRUE},
    {'v',	TXT_HELP_VERSION,			TRUE},
    {0,		TXT_NONE }
};

#define GAME_TABLES(X) \
    X(a_class) X(e_levels) X(passages) X(monsters) X(things) X(arm_info) \
    X(pot_info) X(ring_info) X(scr_info) X(weap_info) X(ws_info)

static struct {
#define TABLE_BYTES(table) unsigned char table[sizeof table];
    GAME_TABLES(TABLE_BYTES)
#undef TABLE_BYTES
} game_defaults;

uint64_t adventure_turns;

void advance_game_turn(void)
{
    if (adventure_turns < UINT64_MAX)
        ++adventure_turns;
}

void format_adventure_time(char *text, size_t size, uint64_t turns, bool journal)
{
    enum { MINUTES_PER_HOUR = 60, HOURS_PER_DAY = 24,
           MINUTES_PER_DAY = MINUTES_PER_HOUR * HOURS_PER_DAY };
    enum { DAYS_PER_YEAR = 365 };
    uint64_t days = turns / MINUTES_PER_DAY;
    unsigned hours = (unsigned)(turns / MINUTES_PER_HOUR % HOURS_PER_DAY);
    unsigned minutes = (unsigned)(turns % MINUTES_PER_HOUR);
    if (journal)
        snprintf(text, size, lang_text(TXT_JOURNAL_TIME), (unsigned long long)(days + 1), hours, minutes);
    else
        snprintf(text, size, "%04lluy %03ud %02uh %02um",
                 (unsigned long long)(days / DAYS_PER_YEAR <= 9999 ? days / DAYS_PER_YEAR : 9999),
                 (unsigned)(days % DAYS_PER_YEAR), hours, minutes);
}

static void clear_item_guesses(struct obj_info *items, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        free(items[i].oi_guess);
}

#define RESTORE_FIELDS(X) \
    X(after) X(again) X(noscore) X(seenstairs) X(amulet) X(door_stop) X(fight_flush) \
    X(firstmove) X(has_hit) X(in_shell) X(inv_describe) X(jump) X(kamikaze) X(lower_msg) \
    X(move_on) X(passgo) X(playing) X(q_comm) X(running) X(save_msg) X(see_floor) \
    X(stat_msg) X(terse) X(to_death) X(tombstone) X(pack_used) X(dir_ch) X(file_name) \
    X(huh) X(p_colors) X(prbuf) X(r_stones) X(runch) X(s_names) X(take) X(whoami) \
    X(ws_made) X(ws_type) X(fruit) X(l_last_comm) X(l_last_dir) X(last_comm) X(last_dir) \
    X(n_objs) X(ntraps) X(hungry_state) X(inpack) X(inv_type) X(level) X(max_level) X(mpos) \
    X(no_food) X(count) X(food_left) X(lastscore) X(no_command) X(no_move) X(purse) X(quiet) \
    X(vf_hit) X(dnum) X(seed) X(delta) X(oldpos) X(stairs) X(player) X(cur_armor) X(cur_ring) \
    X(cur_weapon) X(l_last_pick) X(last_pick) X(lvl_obj) X(mlist) X(max_stats) X(rooms) \
    X(oldrp) X(d_list) X(between) X(nh) X(group) X(adventure_turns) GAME_TABLES(X)

#ifdef MASTER
#define RESTORE_MASTER_FIELDS(X) X(wizard) X(total)
#else
#define RESTORE_MASTER_FIELDS(X)
#endif

struct restore_state {
#define FIELD_BYTES(field) unsigned char field[sizeof field];
    RESTORE_FIELDS(FIELD_BYTES)
    RESTORE_MASTER_FIELDS(FIELD_BYTES)
#undef FIELD_BYTES
};

static void free_adventure_resources(void)
{
    reset_game_items();
    clear_terrain();
    for (size_t i = 0; i < sizeof s_names / sizeof *s_names; ++i)
        free(s_names[i]);
#define CLEAR_GUESSES(table) clear_item_guesses(table, sizeof table / sizeof *table)
    CLEAR_GUESSES(things);
    CLEAR_GUESSES(arm_info);
    CLEAR_GUESSES(pot_info);
    CLEAR_GUESSES(ring_info);
    CLEAR_GUESSES(scr_info);
    CLEAR_GUESSES(weap_info);
    CLEAR_GUESSES(ws_info);
#undef CLEAR_GUESSES
}

static void swap_adventure_storage(void)
{
    swap_game_item_storage();
    swap_terrain_storage();
}

/* 복원이 끝날 때까지 진행 중인 모험의 참조와 메모리 소유권을 함께 보관한다. */
struct restore_state *begin_game_restore(void)
{
    struct restore_state *state = malloc(sizeof *state);
    if (!state)
        return NULL;
#define CAPTURE(field) memcpy(state->field, &field, sizeof field);
    RESTORE_FIELDS(CAPTURE)
    RESTORE_MASTER_FIELDS(CAPTURE)
#undef CAPTURE

    swap_adventure_storage();
    player = (THING){0};
    lvl_obj = mlist = NULL;
    memset(s_names, 0, sizeof s_names);
#ifdef MASTER
    total = 0;
#endif
#define RESET_GUESSES(table) \
    for (size_t i = 0; i < sizeof table / sizeof *table; ++i) \
        table[i].oi_guess = NULL;
    RESET_GUESSES(things)
    RESET_GUESSES(arm_info)
    RESET_GUESSES(pot_info)
    RESET_GUESSES(ring_info)
    RESET_GUESSES(scr_info)
    RESET_GUESSES(weap_info)
    RESET_GUESSES(ws_info)
#undef RESET_GUESSES
    return state;
}

static void exchange_restore_state(struct restore_state *state)
{
#define EXCHANGE(field) { \
    unsigned char saved[sizeof field]; \
    memcpy(saved, &field, sizeof field); \
    memcpy(&field, state->field, sizeof field); \
    memcpy(state->field, saved, sizeof field); \
}
    RESTORE_FIELDS(EXCHANGE)
    RESTORE_MASTER_FIELDS(EXCHANGE)
#undef EXCHANGE
    swap_adventure_storage();
}

void finish_game_restore(struct restore_state *state, bool accepted)
{
    if (accepted)
        exchange_restore_state(state);
    free_adventure_resources();
    exchange_restore_state(state);
    free(state);
}

#undef RESTORE_FIELDS
#undef RESTORE_MASTER_FIELDS

void reset_game_state(void)
{
    static bool defaults_captured;
    static int default_group;
    if (!defaults_captured) {
#define CAPTURE_TABLE(table) memcpy(game_defaults.table, table, sizeof table);
        GAME_TABLES(CAPTURE_TABLE)
#undef CAPTURE_TABLE
        default_group = group;
        defaults_captured = TRUE;
    }

    free_adventure_resources();
    adventure_turns = 0;
#define RESTORE_TABLE(table) memcpy(table, game_defaults.table, sizeof table);
    GAME_TABLES(RESTORE_TABLE)
#undef RESTORE_TABLE

    after = again = seenstairs = amulet = door_stop = fight_flush = firstmove = FALSE;
    got_ltc = has_hit = in_shell = jump = kamikaze = lower_msg = move_on = passgo = FALSE;
    q_comm = running = stat_msg = terse = to_death = FALSE;
    inv_describe = playing = save_msg = see_floor = tombstone = TRUE;
    noscore = n_objs = ntraps = hungry_state = inpack = inv_type = 0;
    max_hit = max_level = mpos = no_food = count = food_left = no_command = 0;
    no_move = purse = quiet = vf_hit = between = orig_dsusp = 0;
    level = 1;
    lastscore = -1;
    group = default_group;
    dir_ch = runch = take = l_last_comm = l_last_dir = last_comm = last_dir = '\0';
    memset(file_name, 0, sizeof file_name);
    memset(whoami, 0, sizeof whoami);
    memset(huh, 0, sizeof huh);
    memset(prbuf, 0, sizeof prbuf);
    memset(fruit, 0, sizeof fruit);
    strcpy(fruit, DEFAULT_FRUIT);
    memset(pack_used, 0, sizeof pack_used);
    memset(p_colors, 0, sizeof p_colors);
    memset(r_stones, 0, sizeof r_stones);
    memset(s_names, 0, sizeof s_names);
    memset(ws_made, 0, sizeof ws_made);
    memset(ws_type, 0, sizeof ws_type);
    memset(d_list, 0, sizeof d_list);
    memset(rooms, 0, sizeof rooms);
    delta = oldpos = stairs = nh = (coord){0};
    cur_armor = cur_ring[0] = cur_ring[1] = cur_weapon = NULL;
    l_last_pick = last_pick = lvl_obj = mlist = NULL;
    player = (THING){0};
    max_stats = (struct stats)INIT_STATS;
    oldrp = NULL;
    reset_game_command();
    reset_game_direction();
    reset_player_facing();
}

#undef GAME_TABLES
