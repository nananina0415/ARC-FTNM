#ifndef DOOM_LANGUAGE_DATA_H
#define DOOM_LANGUAGE_DATA_H

#define DOOM_LANGUAGE_COUNT 1

#ifdef DOOM_SCOREBOARD
#define DOOM_SCOREBOARD_TEXT(value) value,
#else
#define DOOM_SCOREBOARD_TEXT(value)
#endif

typedef enum
{
    TXT_NONE,
    TXT_ALWAYSRUNOFF,
    TXT_ALWAYSRUNON,
    TXT_AMSTR_FOLLOWOFF,
    TXT_AMSTR_FOLLOWON,
    TXT_AMSTR_GRIDOFF,
    TXT_AMSTR_GRIDON,
    TXT_AMSTR_MARKEDSPOT,
    TXT_AMSTR_MARKSCLEARED,
    TXT_C1TEXT,
    TXT_C2TEXT,
    TXT_C3TEXT,
    TXT_C4TEXT,
    TXT_C5TEXT,
    TXT_C6TEXT,
    TXT_CC_ARACH,
    TXT_CC_ARCH,
    TXT_CC_BARON,
    TXT_CC_CACO,
    TXT_CC_CYBER,
    TXT_CC_DEMON,
    TXT_CC_HEAVY,
    TXT_CC_HELL,
    TXT_CC_HERO,
    TXT_CC_IMP,
    TXT_CC_LOST,
    TXT_CC_MANCU,
    TXT_CC_PAIN,
    TXT_CC_REVEN,
    TXT_CC_SHOTGUN,
    TXT_CC_SPIDER,
    TXT_CC_ZOMBIE,
    TXT_CONTROL_ROW_1,
    TXT_CONTROL_ROW_2,
    TXT_CONTROL_ROW_3,
    TXT_CONTROL_ROW_4,
    TXT_CONTROL_ROW_5,
    TXT_CROSSOFF,
    TXT_CROSSON,
    TXT_DETAILHI,
    TXT_DETAILLO,
    TXT_DOOM_CONTROLS_TITLE,
    TXT_DOOM_CONTROL_FIRE,
    TXT_DOOM_CONTROL_MOVE,
    TXT_DOOM_CONTROL_RUN,
    TXT_DOOM_CONTROL_STRAFE,
    TXT_DOOM_CONTROL_TURN,
    TXT_DOOM_CONTROL_USE,
    TXT_DOOM_CONTROL_WEAPON,
    TXT_DOOM_RETURN_TO_TITLE,
    TXT_DOOM_TITLE_PROMPT,
    TXT_DOSY,
    TXT_E1TEXT,
    TXT_E2TEXT,
    TXT_E3TEXT,
    TXT_E4TEXT,
    TXT_EMPTYSTRING,
    TXT_ENDGAME,
    TXT_GAMMALVL0,
    TXT_GAMMALVL1,
    TXT_GAMMALVL2,
    TXT_GAMMALVL3,
    TXT_GAMMALVL4,
    TXT_GGSAVED,
    TXT_GOTARMBONUS,
    TXT_GOTARMOR,
    TXT_GOTBACKPACK,
    TXT_GOTBERSERK,
    TXT_GOTBFG9000,
    TXT_GOTBLUECARD,
    TXT_GOTBLUESKUL,
    TXT_GOTCELL,
    TXT_GOTCELLBOX,
    TXT_GOTCHAINGUN,
    TXT_GOTCHAINSAW,
    TXT_GOTCLIP,
    TXT_GOTCLIPBOX,
    TXT_GOTHTHBONUS,
    TXT_GOTINVIS,
    TXT_GOTINVUL,
    TXT_GOTLAUNCHER,
    TXT_GOTMAP,
    TXT_GOTMEDIKIT,
    TXT_GOTMEDINEED,
    TXT_GOTMEGA,
    TXT_GOTMSPHERE,
    TXT_GOTPLASMA,
    TXT_GOTREDCARD,
    TXT_GOTREDSKULL,
    TXT_GOTROCKBOX,
    TXT_GOTROCKET,
    TXT_GOTSHELLBOX,
    TXT_GOTSHELLS,
    TXT_GOTSHOTGUN,
    TXT_GOTSHOTGUN2,
    TXT_GOTSTIM,
    TXT_GOTSUIT,
    TXT_GOTSUPER,
    TXT_GOTVISOR,
    TXT_GOTYELWCARD,
    TXT_GOTYELWSKUL,
    TXT_HUSTR_1,
    TXT_HUSTR_10,
    TXT_HUSTR_11,
    TXT_HUSTR_12,
    TXT_HUSTR_13,
    TXT_HUSTR_14,
    TXT_HUSTR_15,
    TXT_HUSTR_16,
    TXT_HUSTR_17,
    TXT_HUSTR_18,
    TXT_HUSTR_19,
    TXT_HUSTR_2,
    TXT_HUSTR_20,
    TXT_HUSTR_21,
    TXT_HUSTR_22,
    TXT_HUSTR_23,
    TXT_HUSTR_24,
    TXT_HUSTR_25,
    TXT_HUSTR_26,
    TXT_HUSTR_27,
    TXT_HUSTR_28,
    TXT_HUSTR_29,
    TXT_HUSTR_3,
    TXT_HUSTR_30,
    TXT_HUSTR_31,
    TXT_HUSTR_32,
    TXT_HUSTR_4,
    TXT_HUSTR_5,
    TXT_HUSTR_6,
    TXT_HUSTR_7,
    TXT_HUSTR_8,
    TXT_HUSTR_9,
    TXT_HUSTR_E1M1,
    TXT_HUSTR_E1M2,
    TXT_HUSTR_E1M3,
    TXT_HUSTR_E1M4,
    TXT_HUSTR_E1M5,
    TXT_HUSTR_E1M6,
    TXT_HUSTR_E1M7,
    TXT_HUSTR_E1M8,
    TXT_HUSTR_E1M9,
    TXT_HUSTR_E2M1,
    TXT_HUSTR_E2M2,
    TXT_HUSTR_E2M3,
    TXT_HUSTR_E2M4,
    TXT_HUSTR_E2M5,
    TXT_HUSTR_E2M6,
    TXT_HUSTR_E2M7,
    TXT_HUSTR_E2M8,
    TXT_HUSTR_E2M9,
    TXT_HUSTR_E3M1,
    TXT_HUSTR_E3M2,
    TXT_HUSTR_E3M3,
    TXT_HUSTR_E3M4,
    TXT_HUSTR_E3M5,
    TXT_HUSTR_E3M6,
    TXT_HUSTR_E3M7,
    TXT_HUSTR_E3M8,
    TXT_HUSTR_E3M9,
    TXT_HUSTR_E4M1,
    TXT_HUSTR_E4M2,
    TXT_HUSTR_E4M3,
    TXT_HUSTR_E4M4,
    TXT_HUSTR_E4M5,
    TXT_HUSTR_E4M6,
    TXT_HUSTR_E4M7,
    TXT_HUSTR_E4M8,
    TXT_HUSTR_E4M9,
    TXT_HUSTR_MESSAGESENT,
    TXT_HUSTR_MSGU,
    TXT_HUSTR_NEWLEVEL,
    TXT_HUSTR_PLAYER_TURBO_SUFFIX,
    TXT_HUSTR_PLRBROWN,
    TXT_HUSTR_PLRGREEN,
    TXT_HUSTR_PLRINDIGO,
    TXT_HUSTR_PLRRED,
    TXT_HUSTR_SCREENSHOT_TAKEN,
    TXT_HUSTR_SECRET_FOUND,
    TXT_HUSTR_TALKTOSELF1,
    TXT_HUSTR_TALKTOSELF2,
    TXT_HUSTR_TALKTOSELF3,
    TXT_HUSTR_TALKTOSELF4,
    TXT_HUSTR_TALKTOSELF5,
    TXT_LOADNET,
    TXT_MENU_LANGUAGE,
    TXT_MENU_M_EPI1,
    TXT_MENU_M_EPI2,
    TXT_MENU_M_EPI3,
    TXT_MENU_M_EPI4,
    TXT_MENU_M_EPISOD,
    TXT_MENU_M_HURT,
    TXT_MENU_M_JKILL,
    TXT_MENU_M_LOADG,
    TXT_MENU_M_MESSG,
    TXT_MENU_M_MSENS,
    TXT_MENU_M_MSGOFF,
    TXT_MENU_M_MSGON,
    TXT_MENU_M_MUSVOL,
    TXT_MENU_M_NEWG,
    TXT_MENU_M_NGAME,
    TXT_MENU_M_NMARE,
    TXT_MENU_M_OPTION,
    TXT_MENU_M_OPTTTL,
    TXT_MENU_M_QUITG,
    TXT_MENU_M_ROUGH,
    TXT_MENU_M_SAVEG,
    TXT_MENU_M_SCRNSZ,
    TXT_MENU_M_SFXVOL,
    TXT_MENU_M_SKILL,
    TXT_MENU_M_SVOL,
    TXT_MENU_M_ULTRA,
    TXT_MENU_TXT_ARUN,
    TXT_MENU_TXT_CROS,
    TXT_MENU_TXT_MMOV,
    TXT_MENU_TXT_MOPT,
    TXT_MSGOFF,
    TXT_MSGON,
    TXT_NETEND,
    TXT_NETMSG_PLAYER_LEFT,
    TXT_NEWGAME,
    TXT_NIGHTMARE,
    TXT_P1TEXT,
    TXT_P2TEXT,
    TXT_P3TEXT,
    TXT_P4TEXT,
    TXT_P5TEXT,
    TXT_P6TEXT,
    TXT_PD_BLUEK,
    TXT_PD_BLUEO,
    TXT_PD_REDK,
    TXT_PD_REDO,
    TXT_PD_YELLOWK,
    TXT_PD_YELLOWO,
    TXT_PHUSTR_1,
    TXT_PHUSTR_10,
    TXT_PHUSTR_11,
    TXT_PHUSTR_12,
    TXT_PHUSTR_13,
    TXT_PHUSTR_14,
    TXT_PHUSTR_15,
    TXT_PHUSTR_16,
    TXT_PHUSTR_17,
    TXT_PHUSTR_18,
    TXT_PHUSTR_19,
    TXT_PHUSTR_2,
    TXT_PHUSTR_20,
    TXT_PHUSTR_21,
    TXT_PHUSTR_22,
    TXT_PHUSTR_23,
    TXT_PHUSTR_24,
    TXT_PHUSTR_25,
    TXT_PHUSTR_26,
    TXT_PHUSTR_27,
    TXT_PHUSTR_28,
    TXT_PHUSTR_29,
    TXT_PHUSTR_3,
    TXT_PHUSTR_30,
    TXT_PHUSTR_31,
    TXT_PHUSTR_32,
    TXT_PHUSTR_4,
    TXT_PHUSTR_5,
    TXT_PHUSTR_6,
    TXT_PHUSTR_7,
    TXT_PHUSTR_8,
    TXT_PHUSTR_9,
    TXT_PRESSKEY,
    TXT_PRESSYN,
    TXT_QLOADNET,
    TXT_QLPROMPT,
    TXT_QLPROMPT_1,
    TXT_QLPROMPT_2,
    TXT_QSAVESPOT,
    TXT_QSPROMPT,
    TXT_QSPROMPT_1,
    TXT_QSPROMPT_2,
    TXT_QUITMSG,
    TXT_QUITMSG_BAT_ON_RETURN,
    TXT_QUITMSG_BLASPHEMOUS_TAUNT,
    TXT_QUITMSG_BLOODBATH,
    TXT_QUITMSG_BORING_PROGRAMS,
    TXT_QUITMSG_BOSS_DEATHMATCH,
    TXT_QUITMSG_DEMON_AROUND_CORNER,
    TXT_QUITMSG_DOS_PREFERENCE,
    TXT_QUITMSG_DOS_WORSE,
    TXT_QUITMSG_FEIGNED_INDIFFERENCE,
    TXT_QUITMSG_FORFEIT_BODY_COUNT,
    TXT_QUITMSG_INTERNAL,
    TXT_QUITMSG_LOST_EIGHTH,
    TXT_QUITMSG_MORE_DEMONS,
    TXT_QUITMSG_MORE_MONSTERS_AND_LEVELS,
    TXT_QUITMSG_PROFANITY_ASIDE,
    TXT_QUITMSG_SHAMBLER_AT_PROMPT,
    TXT_QUITMSG_SMACK_FOR_QUITTING,
    TXT_QUITMSG_STILL_SPENDING,
    TXT_QUITMSG_TOAST_ON_RETURN,
    TXT_QUITMSG_VULGAR_CHALLENGE,
    TXT_QUITMSG_VULGAR_DISMISSAL,
    TXT_QUITMSG_VULGAR_THREAT,
    TXT_SAVEDEAD,
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_EMPTY)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_NAME)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_NAME_KEYS)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_NEW)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_OPEN_MENU)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_POINTS)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_SCROLL)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_SKILL)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_TIME)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_TITLE)
    DOOM_SCOREBOARD_TEXT(TXT_SCOREBOARD_WRITE_FAILED)
    TXT_SKILL_EASY,
    TXT_SKILL_HARD,
    TXT_SKILL_NIGHTMARE,
    TXT_SKILL_NORMAL,
    TXT_SKILL_VERY_HARD,
    TXT_STSTR_BEHOLD,
    TXT_STSTR_BEHOLDX,
    TXT_STSTR_CHOPPERS,
    TXT_STSTR_CLEV,
    TXT_STSTR_DQDOFF,
    TXT_STSTR_DQDON,
    TXT_STSTR_FAADDED,
    TXT_STSTR_KFAADDED,
    TXT_STSTR_MUS,
    TXT_STSTR_NCOFF,
    TXT_STSTR_NCON,
    TXT_STSTR_NOMUS,
    TXT_SWSTRING,
    TXT_T1TEXT,
    TXT_T2TEXT,
    TXT_T3TEXT,
    TXT_T4TEXT,
    TXT_T5TEXT,
    TXT_T6TEXT,
    TXT_THUSTR_1,
    TXT_THUSTR_10,
    TXT_THUSTR_11,
    TXT_THUSTR_12,
    TXT_THUSTR_13,
    TXT_THUSTR_14,
    TXT_THUSTR_15,
    TXT_THUSTR_16,
    TXT_THUSTR_17,
    TXT_THUSTR_18,
    TXT_THUSTR_19,
    TXT_THUSTR_2,
    TXT_THUSTR_20,
    TXT_THUSTR_21,
    TXT_THUSTR_22,
    TXT_THUSTR_23,
    TXT_THUSTR_24,
    TXT_THUSTR_25,
    TXT_THUSTR_26,
    TXT_THUSTR_27,
    TXT_THUSTR_28,
    TXT_THUSTR_29,
    TXT_THUSTR_3,
    TXT_THUSTR_30,
    TXT_THUSTR_31,
    TXT_THUSTR_32,
    TXT_THUSTR_4,
    TXT_THUSTR_5,
    TXT_THUSTR_6,
    TXT_THUSTR_7,
    TXT_THUSTR_8,
    TXT_THUSTR_9,
    TXT_COUNT
} doom_text_id_t;

#define DOOM_LANGUAGE_VALUES_0 \
    0, \
    DOOM_TEXT("Always run OFF"), /* ALWAYSRUNOFF */ \
    DOOM_TEXT("Always run ON"), /* ALWAYSRUNON */ \
    DOOM_TEXT("Follow Mode OFF"), /* AMSTR_FOLLOWOFF */ \
    DOOM_TEXT("Follow Mode ON"), /* AMSTR_FOLLOWON */ \
    DOOM_TEXT("Grid OFF"), /* AMSTR_GRIDOFF */ \
    DOOM_TEXT("Grid ON"), /* AMSTR_GRIDON */ \
    DOOM_TEXT("Marked Spot"), /* AMSTR_MARKEDSPOT */ \
    DOOM_TEXT("All Marks Cleared"), /* AMSTR_MARKSCLEARED */ \
    DOOM_TEXT("YOU HAVE ENTERED DEEPLY INTO THE INFESTED\n") DOOM_TEXT("STARPORT. BUT SOMETHING IS WRONG. THE\n") DOOM_TEXT("MONSTERS HAVE BROUGHT THEIR OWN REALITY\n") DOOM_TEXT("WITH THEM, AND THE STARPORT'S TECHNOLOGY\n") DOOM_TEXT("IS BEING SUBVERTED BY THEIR PRESENCE.\n") DOOM_TEXT("\n") DOOM_TEXT("AHEAD, YOU SEE AN OUTPOST OF HELL, A\n") DOOM_TEXT("FORTIFIED ZONE. IF YOU CAN GET PAST IT,\n") DOOM_TEXT("YOU CAN PENETRATE INTO THE HAUNTED HEART\n") DOOM_TEXT("OF THE STARBASE AND FIND THE CONTROLLING\n") DOOM_TEXT("SWITCH WHICH HOLDS EARTH'S POPULATION\n") DOOM_TEXT("HOSTAGE."), /* C1TEXT */ \
    DOOM_TEXT("YOU HAVE WON! YOUR VICTORY HAS ENABLED\n") DOOM_TEXT("HUMANKIND TO EVACUATE EARTH AND ESCAPE\n") DOOM_TEXT("THE NIGHTMARE.  NOW YOU ARE THE ONLY\n") DOOM_TEXT("HUMAN LEFT ON THE FACE OF THE PLANET.\n") DOOM_TEXT("CANNIBAL MUTATIONS, CARNIVOROUS ALIENS,\n") DOOM_TEXT("AND EVIL SPIRITS ARE YOUR ONLY NEIGHBORS.\n") DOOM_TEXT("YOU SIT BACK AND WAIT FOR DEATH, CONTENT\n") DOOM_TEXT("THAT YOU HAVE SAVED YOUR SPECIES.\n") DOOM_TEXT("\n") DOOM_TEXT("BUT THEN, EARTH CONTROL BEAMS DOWN A\n") DOOM_TEXT("MESSAGE FROM SPACE: \"SENSORS HAVE LOCATED\n") DOOM_TEXT("THE SOURCE OF THE ALIEN INVASION. IF YOU\n") DOOM_TEXT("GO THERE, YOU MAY BE ABLE TO BLOCK THEIR\n") DOOM_TEXT("ENTRY.  THE ALIEN BASE IS IN THE HEART OF\n") DOOM_TEXT("YOUR OWN HOME CITY, NOT FAR FROM THE\n") DOOM_TEXT("STARPORT.\" SLOWLY AND PAINFULLY YOU GET\n") DOOM_TEXT("UP AND RETURN TO THE FRAY."), /* C2TEXT */ \
    DOOM_TEXT("YOU ARE AT THE CORRUPT HEART OF THE CITY,\n") DOOM_TEXT("SURROUNDED BY THE CORPSES OF YOUR ENEMIES.\n") DOOM_TEXT("YOU SEE NO WAY TO DESTROY THE CREATURES'\n") DOOM_TEXT("ENTRYWAY ON THIS SIDE, SO YOU CLENCH YOUR\n") DOOM_TEXT("TEETH AND PLUNGE THROUGH IT.\n") DOOM_TEXT("\n") DOOM_TEXT("THERE MUST BE A WAY TO CLOSE IT ON THE\n") DOOM_TEXT("OTHER SIDE. WHAT DO YOU CARE IF YOU'VE\n") DOOM_TEXT("GOT TO GO THROUGH HELL TO GET TO IT?"), /* C3TEXT */ \
    DOOM_TEXT("THE HORRENDOUS VISAGE OF THE BIGGEST\n") DOOM_TEXT("DEMON YOU'VE EVER SEEN CRUMBLES BEFORE\n") DOOM_TEXT("YOU, AFTER YOU PUMP YOUR ROCKETS INTO\n") DOOM_TEXT("HIS EXPOSED BRAIN. THE MONSTER SHRIVELS\n") DOOM_TEXT("UP AND DIES, ITS THRASHING LIMBS\n") DOOM_TEXT("DEVASTATING UNTOLD MILES OF HELL'S\n") DOOM_TEXT("SURFACE.\n") DOOM_TEXT("\n") DOOM_TEXT("YOU'VE DONE IT. THE INVASION IS OVER.\n") DOOM_TEXT("EARTH IS SAVED. HELL IS A WRECK. YOU\n") DOOM_TEXT("WONDER WHERE BAD FOLKS WILL GO WHEN THEY\n") DOOM_TEXT("DIE, NOW. WIPING THE SWEAT FROM YOUR\n") DOOM_TEXT("FOREHEAD YOU BEGIN THE LONG TREK BACK\n") DOOM_TEXT("HOME. REBUILDING EARTH OUGHT TO BE A\n") DOOM_TEXT("LOT MORE FUN THAN RUINING IT WAS.\n"), /* C4TEXT */ \
    DOOM_TEXT("CONGRATULATIONS, YOU'VE FOUND THE SECRET\n") DOOM_TEXT("LEVEL! LOOKS LIKE IT'S BEEN BUILT BY\n") DOOM_TEXT("HUMANS, RATHER THAN DEMONS. YOU WONDER\n") DOOM_TEXT("WHO THE INMATES OF THIS CORNER OF HELL\n") DOOM_TEXT("WILL BE."), /* C5TEXT */ \
    DOOM_TEXT("CONGRATULATIONS, YOU'VE FOUND THE\n") DOOM_TEXT("SUPER SECRET LEVEL!  YOU'D BETTER\n") DOOM_TEXT("BLAZE THROUGH THIS ONE!\n"), /* C6TEXT */ \
    DOOM_TEXT("ARACHNOTRON"), /* CC_ARACH */ \
    DOOM_TEXT("ARCH-VILE"), /* CC_ARCH */ \
    DOOM_TEXT("BARON OF HELL"), /* CC_BARON */ \
    DOOM_TEXT("CACODEMON"), /* CC_CACO */ \
    DOOM_TEXT("THE CYBERDEMON"), /* CC_CYBER */ \
    DOOM_TEXT("DEMON"), /* CC_DEMON */ \
    DOOM_TEXT("HEAVY WEAPON DUDE"), /* CC_HEAVY */ \
    DOOM_TEXT("HELL KNIGHT"), /* CC_HELL */ \
    DOOM_TEXT("OUR HERO"), /* CC_HERO */ \
    DOOM_TEXT("IMP"), /* CC_IMP */ \
    DOOM_TEXT("LOST SOUL"), /* CC_LOST */ \
    DOOM_TEXT("MANCUBUS"), /* CC_MANCU */ \
    DOOM_TEXT("PAIN ELEMENTAL"), /* CC_PAIN */ \
    DOOM_TEXT("REVENANT"), /* CC_REVEN */ \
    DOOM_TEXT("SHOTGUN GUY"), /* CC_SHOTGUN */ \
    DOOM_TEXT("THE SPIDER MASTERMIND"), /* CC_SPIDER */ \
    DOOM_TEXT("ZOMBIEMAN"), /* CC_ZOMBIE */ \
    DOOM_TEXT("Mouse: aim and fire"), /* CONTROL_ROW_1 */ \
    DOOM_TEXT("1-7: weapons  Tab: map"), /* CONTROL_ROW_2 */ \
    DOOM_TEXT("Esc: open / close menu"), /* CONTROL_ROW_3 */ \
    DOOM_TEXT("Enter: select  Backspace: back"), /* CONTROL_ROW_4 */ \
    DOOM_TEXT("Y: confirm  N: cancel"), /* CONTROL_ROW_5 */ \
    DOOM_TEXT("Crosshair OFF"), /* CROSSOFF */ \
    DOOM_TEXT("Crosshair ON"), /* CROSSON */ \
    DOOM_TEXT("High detail"), /* DETAILHI */ \
    DOOM_TEXT("Low detail"), /* DETAILLO */ \
    DOOM_TEXT("CONTROLS"), /* DOOM_CONTROLS_TITLE */ \
    DOOM_TEXT("Fire"), /* DOOM_CONTROL_FIRE */ \
    DOOM_TEXT("Move forward / back"), /* DOOM_CONTROL_MOVE */ \
    DOOM_TEXT("Run"), /* DOOM_CONTROL_RUN */ \
    DOOM_TEXT("Strafe left / right"), /* DOOM_CONTROL_STRAFE */ \
    DOOM_TEXT("Turn left / right"), /* DOOM_CONTROL_TURN */ \
    DOOM_TEXT("Open doors / use switches"), /* DOOM_CONTROL_USE */ \
    DOOM_TEXT("Previous / next weapon"), /* DOOM_CONTROL_WEAPON */ \
    DOOM_TEXT("RETURN TO TITLE"), /* DOOM_RETURN_TO_TITLE */ \
    DOOM_TEXT(""), /* DOOM_TITLE_PROMPT */ \
    DOOM_TEXT("(press y to quit)"), /* DOSY */ \
    DOOM_TEXT("Once you beat the big badasses and\n") DOOM_TEXT("clean out the moon base you're supposed\n") DOOM_TEXT("to win, aren't you? Aren't you? Where's\n") DOOM_TEXT("your fat reward and ticket home? What\n") DOOM_TEXT("the hell is this? It's not supposed to\n") DOOM_TEXT("end this way!\n") DOOM_TEXT("\n") DOOM_TEXT("It stinks like rotten meat, but looks\n") DOOM_TEXT("like the lost Deimos base.  Looks like\n") DOOM_TEXT("you're stuck on The Shores of Hell.\n") DOOM_TEXT("The only way out is through.\n") DOOM_TEXT("\n") DOOM_TEXT("To continue the DOOM experience, play\n") DOOM_TEXT("The Shores of Hell and its amazing\n") DOOM_TEXT("sequel, Inferno!\n"), /* E1TEXT */ \
    DOOM_TEXT("You've done it! The hideous cyber-\n") DOOM_TEXT("demon lord that ruled the lost Deimos\n") DOOM_TEXT("moon base has been slain and you\n") DOOM_TEXT("are triumphant! But ... where are\n") DOOM_TEXT("you? You clamber to the edge of the\n") DOOM_TEXT("moon and look down to see the awful\n") DOOM_TEXT("truth.\n") DOOM_TEXT("\n") DOOM_TEXT("Deimos floats above Hell itself!\n") DOOM_TEXT("You've never heard of anyone escaping\n") DOOM_TEXT("from Hell, but you'll make the bastards\n") DOOM_TEXT("sorry they ever heard of you! Quickly,\n") DOOM_TEXT("you rappel down to  the surface of\n") DOOM_TEXT("Hell.\n") DOOM_TEXT("\n") DOOM_TEXT("Now, it's on to the final chapter of\n") DOOM_TEXT("DOOM! -- Inferno."), /* E2TEXT */ \
    DOOM_TEXT("The loathsome spiderdemon that\n") DOOM_TEXT("masterminded the invasion of the moon\n") DOOM_TEXT("bases and caused so much death has had\n") DOOM_TEXT("its ass kicked for all time.\n") DOOM_TEXT("\n") DOOM_TEXT("A hidden doorway opens and you enter.\n") DOOM_TEXT("You've proven too tough for Hell to\n") DOOM_TEXT("contain, and now Hell at last plays\n") DOOM_TEXT("fair -- for you emerge from the door\n") DOOM_TEXT("to see the green fields of Earth!\n") DOOM_TEXT("Home at last.\n") DOOM_TEXT("\n") DOOM_TEXT("You wonder what's been happening on\n") DOOM_TEXT("Earth while you were battling evil\n") DOOM_TEXT("unleashed. It's good that no Hell-\n") DOOM_TEXT("spawn could have come through that\n") DOOM_TEXT("door with you ..."), /* E3TEXT */ \
    DOOM_TEXT("the spider mastermind must have sent forth\n") DOOM_TEXT("its legions of hellspawn before your\n") DOOM_TEXT("final confrontation with that terrible\n") DOOM_TEXT("beast from hell.  but you stepped forward\n") DOOM_TEXT("and brought forth eternal damnation and\n") DOOM_TEXT("suffering upon the horde as a true hero\n") DOOM_TEXT("would in the face of something so evil.\n") DOOM_TEXT("\n") DOOM_TEXT("besides, someone was gonna pay for what\n") DOOM_TEXT("happened to daisy, your pet rabbit.\n") DOOM_TEXT("\n") DOOM_TEXT("but now, you see spread before you more\n") DOOM_TEXT("potential pain and gibbitude as a nation\n") DOOM_TEXT("of demons run amok among our cities.\n") DOOM_TEXT("\n") DOOM_TEXT("next stop, hell on earth!"), /* E4TEXT */ \
    DOOM_TEXT("empty slot"), /* EMPTYSTRING */ \
    DOOM_TEXT("Return to the title screen?\n\n") DOOM_TEXT("press y or n."), /* ENDGAME */ \
    DOOM_TEXT("Gamma correction OFF"), /* GAMMALVL0 */ \
    DOOM_TEXT("Gamma correction level 1"), /* GAMMALVL1 */ \
    DOOM_TEXT("Gamma correction level 2"), /* GAMMALVL2 */ \
    DOOM_TEXT("Gamma correction level 3"), /* GAMMALVL3 */ \
    DOOM_TEXT("Gamma correction level 4"), /* GAMMALVL4 */ \
    DOOM_TEXT("game saved."), /* GGSAVED */ \
    DOOM_TEXT("Picked up an armor bonus."), /* GOTARMBONUS */ \
    DOOM_TEXT("Picked up the armor."), /* GOTARMOR */ \
    DOOM_TEXT("Picked up a backpack full of ammo!"), /* GOTBACKPACK */ \
    DOOM_TEXT("Berserk!"), /* GOTBERSERK */ \
    DOOM_TEXT("You got the BFG9000!  Oh, yes."), /* GOTBFG9000 */ \
    DOOM_TEXT("Picked up a blue keycard."), /* GOTBLUECARD */ \
    DOOM_TEXT("Picked up a blue skull key."), /* GOTBLUESKUL */ \
    DOOM_TEXT("Picked up an energy cell."), /* GOTCELL */ \
    DOOM_TEXT("Picked up an energy cell pack."), /* GOTCELLBOX */ \
    DOOM_TEXT("You got the chaingun!"), /* GOTCHAINGUN */ \
    DOOM_TEXT("A chainsaw!  Find some meat!"), /* GOTCHAINSAW */ \
    DOOM_TEXT("Picked up a clip."), /* GOTCLIP */ \
    DOOM_TEXT("Picked up a box of bullets."), /* GOTCLIPBOX */ \
    DOOM_TEXT("Picked up a health bonus."), /* GOTHTHBONUS */ \
    DOOM_TEXT("Partial Invisibility"), /* GOTINVIS */ \
    DOOM_TEXT("Invulnerability!"), /* GOTINVUL */ \
    DOOM_TEXT("You got the rocket launcher!"), /* GOTLAUNCHER */ \
    DOOM_TEXT("Computer Area Map"), /* GOTMAP */ \
    DOOM_TEXT("Picked up a medikit."), /* GOTMEDIKIT */ \
    DOOM_TEXT("Picked up a medikit that you REALLY need!"), /* GOTMEDINEED */ \
    DOOM_TEXT("Picked up the MegaArmor!"), /* GOTMEGA */ \
    DOOM_TEXT("MegaSphere!"), /* GOTMSPHERE */ \
    DOOM_TEXT("You got the plasma gun!"), /* GOTPLASMA */ \
    DOOM_TEXT("Picked up a red keycard."), /* GOTREDCARD */ \
    DOOM_TEXT("Picked up a red skull key."), /* GOTREDSKULL */ \
    DOOM_TEXT("Picked up a box of rockets."), /* GOTROCKBOX */ \
    DOOM_TEXT("Picked up a rocket."), /* GOTROCKET */ \
    DOOM_TEXT("Picked up a box of shotgun shells."), /* GOTSHELLBOX */ \
    DOOM_TEXT("Picked up 4 shotgun shells."), /* GOTSHELLS */ \
    DOOM_TEXT("You got the shotgun!"), /* GOTSHOTGUN */ \
    DOOM_TEXT("You got the super shotgun!"), /* GOTSHOTGUN2 */ \
    DOOM_TEXT("Picked up a stimpack."), /* GOTSTIM */ \
    DOOM_TEXT("Radiation Shielding Suit"), /* GOTSUIT */ \
    DOOM_TEXT("Supercharge!"), /* GOTSUPER */ \
    DOOM_TEXT("Light Amplification Visor"), /* GOTVISOR */ \
    DOOM_TEXT("Picked up a yellow keycard."), /* GOTYELWCARD */ \
    DOOM_TEXT("Picked up a yellow skull key."), /* GOTYELWSKUL */ \
    DOOM_TEXT("level 1: entryway"), /* HUSTR_1 */ \
    DOOM_TEXT("level 10: refueling base"), /* HUSTR_10 */ \
    DOOM_TEXT("level 11: 'o' of destruction!"), /* HUSTR_11 */ \
    DOOM_TEXT("level 12: the factory"), /* HUSTR_12 */ \
    DOOM_TEXT("level 13: downtown"), /* HUSTR_13 */ \
    DOOM_TEXT("level 14: the inmost dens"), /* HUSTR_14 */ \
    DOOM_TEXT("level 15: industrial zone"), /* HUSTR_15 */ \
    DOOM_TEXT("level 16: suburbs"), /* HUSTR_16 */ \
    DOOM_TEXT("level 17: tenements"), /* HUSTR_17 */ \
    DOOM_TEXT("level 18: the courtyard"), /* HUSTR_18 */ \
    DOOM_TEXT("level 19: the citadel"), /* HUSTR_19 */ \
    DOOM_TEXT("level 2: underhalls"), /* HUSTR_2 */ \
    DOOM_TEXT("level 20: gotcha!"), /* HUSTR_20 */ \
    DOOM_TEXT("level 21: nirvana"), /* HUSTR_21 */ \
    DOOM_TEXT("level 22: the catacombs"), /* HUSTR_22 */ \
    DOOM_TEXT("level 23: barrels o' fun"), /* HUSTR_23 */ \
    DOOM_TEXT("level 24: the chasm"), /* HUSTR_24 */ \
    DOOM_TEXT("level 25: bloodfalls"), /* HUSTR_25 */ \
    DOOM_TEXT("level 26: the abandoned mines"), /* HUSTR_26 */ \
    DOOM_TEXT("level 27: monster condo"), /* HUSTR_27 */ \
    DOOM_TEXT("level 28: the spirit world"), /* HUSTR_28 */ \
    DOOM_TEXT("level 29: the living end"), /* HUSTR_29 */ \
    DOOM_TEXT("level 3: the gantlet"), /* HUSTR_3 */ \
    DOOM_TEXT("level 30: icon of sin"), /* HUSTR_30 */ \
    DOOM_TEXT("level 31: wolfenstein"), /* HUSTR_31 */ \
    DOOM_TEXT("level 32: grosse"), /* HUSTR_32 */ \
    DOOM_TEXT("level 4: the focus"), /* HUSTR_4 */ \
    DOOM_TEXT("level 5: the waste tunnels"), /* HUSTR_5 */ \
    DOOM_TEXT("level 6: the crusher"), /* HUSTR_6 */ \
    DOOM_TEXT("level 7: dead simple"), /* HUSTR_7 */ \
    DOOM_TEXT("level 8: tricks and traps"), /* HUSTR_8 */ \
    DOOM_TEXT("level 9: the pit"), /* HUSTR_9 */ \
    DOOM_TEXT("E1M1: Hangar"), /* HUSTR_E1M1 */ \
    DOOM_TEXT("E1M2: Nuclear Plant"), /* HUSTR_E1M2 */ \
    DOOM_TEXT("E1M3: Toxin Refinery"), /* HUSTR_E1M3 */ \
    DOOM_TEXT("E1M4: Command Control"), /* HUSTR_E1M4 */ \
    DOOM_TEXT("E1M5: Phobos Lab"), /* HUSTR_E1M5 */ \
    DOOM_TEXT("E1M6: Central Processing"), /* HUSTR_E1M6 */ \
    DOOM_TEXT("E1M7: Computer Station"), /* HUSTR_E1M7 */ \
    DOOM_TEXT("E1M8: Phobos Anomaly"), /* HUSTR_E1M8 */ \
    DOOM_TEXT("E1M9: Military Base"), /* HUSTR_E1M9 */ \
    DOOM_TEXT("E2M1: Deimos Anomaly"), /* HUSTR_E2M1 */ \
    DOOM_TEXT("E2M2: Containment Area"), /* HUSTR_E2M2 */ \
    DOOM_TEXT("E2M3: Refinery"), /* HUSTR_E2M3 */ \
    DOOM_TEXT("E2M4: Deimos Lab"), /* HUSTR_E2M4 */ \
    DOOM_TEXT("E2M5: Command Center"), /* HUSTR_E2M5 */ \
    DOOM_TEXT("E2M6: Halls of the Damned"), /* HUSTR_E2M6 */ \
    DOOM_TEXT("E2M7: Spawning Vats"), /* HUSTR_E2M7 */ \
    DOOM_TEXT("E2M8: Tower of Babel"), /* HUSTR_E2M8 */ \
    DOOM_TEXT("E2M9: Fortress of Mystery"), /* HUSTR_E2M9 */ \
    DOOM_TEXT("E3M1: Hell Keep"), /* HUSTR_E3M1 */ \
    DOOM_TEXT("E3M2: Slough of Despair"), /* HUSTR_E3M2 */ \
    DOOM_TEXT("E3M3: Pandemonium"), /* HUSTR_E3M3 */ \
    DOOM_TEXT("E3M4: House of Pain"), /* HUSTR_E3M4 */ \
    DOOM_TEXT("E3M5: Unholy Cathedral"), /* HUSTR_E3M5 */ \
    DOOM_TEXT("E3M6: Mt. Erebus"), /* HUSTR_E3M6 */ \
    DOOM_TEXT("E3M7: Limbo"), /* HUSTR_E3M7 */ \
    DOOM_TEXT("E3M8: Dis"), /* HUSTR_E3M8 */ \
    DOOM_TEXT("E3M9: Warrens"), /* HUSTR_E3M9 */ \
    DOOM_TEXT("E4M1: Hell Beneath"), /* HUSTR_E4M1 */ \
    DOOM_TEXT("E4M2: Perfect Hatred"), /* HUSTR_E4M2 */ \
    DOOM_TEXT("E4M3: Sever The Wicked"), /* HUSTR_E4M3 */ \
    DOOM_TEXT("E4M4: Unruly Evil"), /* HUSTR_E4M4 */ \
    DOOM_TEXT("E4M5: They Will Repent"), /* HUSTR_E4M5 */ \
    DOOM_TEXT("E4M6: Against Thee Wickedly"), /* HUSTR_E4M6 */ \
    DOOM_TEXT("E4M7: And Hell Followed"), /* HUSTR_E4M7 */ \
    DOOM_TEXT("E4M8: Unto The Cruel"), /* HUSTR_E4M8 */ \
    DOOM_TEXT("E4M9: Fear"), /* HUSTR_E4M9 */ \
    DOOM_TEXT("[Message Sent]"), /* HUSTR_MESSAGESENT */ \
    DOOM_TEXT("[Message unsent]"), /* HUSTR_MSGU */ \
    DOOM_TEXT("NEWLEVEL"), /* HUSTR_NEWLEVEL */ \
    DOOM_TEXT(" is turbo!"), /* HUSTR_PLAYER_TURBO_SUFFIX */ \
    DOOM_TEXT("Brown: "), /* HUSTR_PLRBROWN */ \
    DOOM_TEXT("Green: "), /* HUSTR_PLRGREEN */ \
    DOOM_TEXT("Indigo: "), /* HUSTR_PLRINDIGO */ \
    DOOM_TEXT("Red: "), /* HUSTR_PLRRED */ \
    DOOM_TEXT("screen shot"), /* HUSTR_SCREENSHOT_TAKEN */ \
    DOOM_TEXT("A secret is revealed!"), /* HUSTR_SECRET_FOUND */ \
    DOOM_TEXT("You mumble to yourself"), /* HUSTR_TALKTOSELF1 */ \
    DOOM_TEXT("Who's there?"), /* HUSTR_TALKTOSELF2 */ \
    DOOM_TEXT("You scare yourself"), /* HUSTR_TALKTOSELF3 */ \
    DOOM_TEXT("You start to rave"), /* HUSTR_TALKTOSELF4 */ \
    DOOM_TEXT("You've lost it..."), /* HUSTR_TALKTOSELF5 */ \
    DOOM_TEXT("you can't do load while in a net game!\n\n") DOOM_TEXT("press a key."), /* LOADNET */ \
    DOOM_TEXT("Language"), /* MENU_LANGUAGE */ \
    DOOM_TEXT("Knee-Deep in the Dead"), /* MENU_M_EPI1 */ \
    DOOM_TEXT("The Shores of Hell"), /* MENU_M_EPI2 */ \
    DOOM_TEXT("Inferno"), /* MENU_M_EPI3 */ \
    DOOM_TEXT("Thy Flesh Consumed"), /* MENU_M_EPI4 */ \
    DOOM_TEXT("Choose Episode"), /* MENU_M_EPISOD */ \
    DOOM_TEXT("Hurt Me Plenty"), /* MENU_M_HURT */ \
    DOOM_TEXT("I'm Too Young to Die"), /* MENU_M_JKILL */ \
    DOOM_TEXT("Load Game"), /* MENU_M_LOADG */ \
    DOOM_TEXT("Messages"), /* MENU_M_MESSG */ \
    DOOM_TEXT("Mouse Sensitivity"), /* MENU_M_MSENS */ \
    DOOM_TEXT("Off"), /* MENU_M_MSGOFF */ \
    DOOM_TEXT("On"), /* MENU_M_MSGON */ \
    DOOM_TEXT("Music Volume"), /* MENU_M_MUSVOL */ \
    DOOM_TEXT("New Game"), /* MENU_M_NEWG */ \
    DOOM_TEXT("New Game"), /* MENU_M_NGAME */ \
    DOOM_TEXT("Nightmare!"), /* MENU_M_NMARE */ \
    DOOM_TEXT("Settings"), /* MENU_M_OPTION */ \
    DOOM_TEXT("Settings"), /* MENU_M_OPTTTL */ \
    DOOM_TEXT("Quit Game"), /* MENU_M_QUITG */ \
    DOOM_TEXT("Hey, Not Too Rough"), /* MENU_M_ROUGH */ \
    DOOM_TEXT("Save Game"), /* MENU_M_SAVEG */ \
    DOOM_TEXT("Screen Size"), /* MENU_M_SCRNSZ */ \
    DOOM_TEXT("Sound Effects Volume"), /* MENU_M_SFXVOL */ \
    DOOM_TEXT("Choose Difficulty"), /* MENU_M_SKILL */ \
    DOOM_TEXT("Sound Volume"), /* MENU_M_SVOL */ \
    DOOM_TEXT("Ultra-Violence"), /* MENU_M_ULTRA */ \
    DOOM_TEXT("Always Run"), /* MENU_TXT_ARUN */ \
    DOOM_TEXT("Crosshair"), /* MENU_TXT_CROS */ \
    DOOM_TEXT("Mouse Move"), /* MENU_TXT_MMOV */ \
    DOOM_TEXT("Mouse Settings"), /* MENU_TXT_MOPT */ \
    DOOM_TEXT("Messages OFF"), /* MSGOFF */ \
    DOOM_TEXT("Messages ON"), /* MSGON */ \
    DOOM_TEXT("you can't end a netgame!\n\n") DOOM_TEXT("press a key."), /* NETEND */ \
    DOOM_TEXT("Player 1 left the game"), /* NETMSG_PLAYER_LEFT */ \
    DOOM_TEXT("you can't start a new game\n") DOOM_TEXT("while in a network game.\n\n") DOOM_TEXT("press a key."), /* NEWGAME */ \
    DOOM_TEXT("are you sure? this skill level\n") DOOM_TEXT("isn't even remotely fair.\n\n") DOOM_TEXT("press y or n."), /* NIGHTMARE */ \
    DOOM_TEXT("You gloat over the steaming carcass of the\n") DOOM_TEXT("Guardian.  With its death, you've wrested\n") DOOM_TEXT("the Accelerator from the stinking claws\n") DOOM_TEXT("of Hell.  You relax and glance around the\n") DOOM_TEXT("room.  Damn!  There was supposed to be at\n") DOOM_TEXT("least one working prototype, but you can't\n") DOOM_TEXT("see it. The demons must have taken it.\n") DOOM_TEXT("\n") DOOM_TEXT("You must find the prototype, or all your\n") DOOM_TEXT("struggles will have been wasted. Keep\n") DOOM_TEXT("moving, keep fighting, keep killing.\n") DOOM_TEXT("Oh yes, keep living, too."), /* P1TEXT */ \
    DOOM_TEXT("Even the deadly Arch-Vile labyrinth could\n") DOOM_TEXT("not stop you, and you've gotten to the\n") DOOM_TEXT("prototype Accelerator which is soon\n") DOOM_TEXT("efficiently and permanently deactivated.\n") DOOM_TEXT("\n") DOOM_TEXT("You're good at that kind of thing."), /* P2TEXT */ \
    DOOM_TEXT("You've bashed and battered your way into\n") DOOM_TEXT("the heart of the devil-hive.  Time for a\n") DOOM_TEXT("Search-and-Destroy mission, aimed at the\n") DOOM_TEXT("Gatekeeper, whose foul offspring is\n") DOOM_TEXT("cascading to Earth.  Yeah, he's bad. But\n") DOOM_TEXT("you know who's worse!\n") DOOM_TEXT("\n") DOOM_TEXT("Grinning evilly, you check your gear, and\n") DOOM_TEXT("get ready to give the bastard a little Hell\n") DOOM_TEXT("of your own making!"), /* P3TEXT */ \
    DOOM_TEXT("The Gatekeeper's evil face is splattered\n") DOOM_TEXT("all over the place.  As its tattered corpse\n") DOOM_TEXT("collapses, an inverted Gate forms and\n") DOOM_TEXT("sucks down the shards of the last\n") DOOM_TEXT("prototype Accelerator, not to mention the\n") DOOM_TEXT("few remaining demons.  You're done. Hell\n") DOOM_TEXT("has gone back to pounding bad dead folks \n") DOOM_TEXT("instead of good live ones.  Remember to\n") DOOM_TEXT("tell your grandkids to put a rocket\n") DOOM_TEXT("launcher in your coffin. If you go to Hell\n") DOOM_TEXT("when you die, you'll need it for some\n") DOOM_TEXT("final cleaning-up ..."), /* P4TEXT */ \
    DOOM_TEXT("You've found the second-hardest level we\n") DOOM_TEXT("got. Hope you have a saved game a level or\n") DOOM_TEXT("two previous.  If not, be prepared to die\n") DOOM_TEXT("aplenty. For master marines only."), /* P5TEXT */ \
    DOOM_TEXT("Betcha wondered just what WAS the hardest\n") DOOM_TEXT("level we had ready for ya?  Now you know.\n") DOOM_TEXT("No one gets out alive."), /* P6TEXT */ \
    DOOM_TEXT("You need a blue key to open this door"), /* PD_BLUEK */ \
    DOOM_TEXT("You need a blue key to activate this object"), /* PD_BLUEO */ \
    DOOM_TEXT("You need a red key to open this door"), /* PD_REDK */ \
    DOOM_TEXT("You need a red key to activate this object"), /* PD_REDO */ \
    DOOM_TEXT("You need a yellow key to open this door"), /* PD_YELLOWK */ \
    DOOM_TEXT("You need a yellow key to activate this object"), /* PD_YELLOWO */ \
    DOOM_TEXT("level 1: congo"), /* PHUSTR_1 */ \
    DOOM_TEXT("level 10: onslaught"), /* PHUSTR_10 */ \
    DOOM_TEXT("level 11: hunted"), /* PHUSTR_11 */ \
    DOOM_TEXT("level 12: speed"), /* PHUSTR_12 */ \
    DOOM_TEXT("level 13: the crypt"), /* PHUSTR_13 */ \
    DOOM_TEXT("level 14: genesis"), /* PHUSTR_14 */ \
    DOOM_TEXT("level 15: the twilight"), /* PHUSTR_15 */ \
    DOOM_TEXT("level 16: the omen"), /* PHUSTR_16 */ \
    DOOM_TEXT("level 17: compound"), /* PHUSTR_17 */ \
    DOOM_TEXT("level 18: neurosphere"), /* PHUSTR_18 */ \
    DOOM_TEXT("level 19: nme"), /* PHUSTR_19 */ \
    DOOM_TEXT("level 2: well of souls"), /* PHUSTR_2 */ \
    DOOM_TEXT("level 20: the death domain"), /* PHUSTR_20 */ \
    DOOM_TEXT("level 21: slayer"), /* PHUSTR_21 */ \
    DOOM_TEXT("level 22: impossible mission"), /* PHUSTR_22 */ \
    DOOM_TEXT("level 23: tombstone"), /* PHUSTR_23 */ \
    DOOM_TEXT("level 24: the final frontier"), /* PHUSTR_24 */ \
    DOOM_TEXT("level 25: the temple of darkness"), /* PHUSTR_25 */ \
    DOOM_TEXT("level 26: bunker"), /* PHUSTR_26 */ \
    DOOM_TEXT("level 27: anti-christ"), /* PHUSTR_27 */ \
    DOOM_TEXT("level 28: the sewers"), /* PHUSTR_28 */ \
    DOOM_TEXT("level 29: odyssey of noises"), /* PHUSTR_29 */ \
    DOOM_TEXT("level 3: aztec"), /* PHUSTR_3 */ \
    DOOM_TEXT("level 30: the gateway of hell"), /* PHUSTR_30 */ \
    DOOM_TEXT("level 31: cyberden"), /* PHUSTR_31 */ \
    DOOM_TEXT("level 32: go 2 it"), /* PHUSTR_32 */ \
    DOOM_TEXT("level 4: caged"), /* PHUSTR_4 */ \
    DOOM_TEXT("level 5: ghost town"), /* PHUSTR_5 */ \
    DOOM_TEXT("level 6: baron's lair"), /* PHUSTR_6 */ \
    DOOM_TEXT("level 7: caughtyard"), /* PHUSTR_7 */ \
    DOOM_TEXT("level 8: realm"), /* PHUSTR_8 */ \
    DOOM_TEXT("level 9: abattoire"), /* PHUSTR_9 */ \
    DOOM_TEXT("press a key."), /* PRESSKEY */ \
    DOOM_TEXT("press y or n."), /* PRESSYN */ \
    DOOM_TEXT("you can't quickload during a netgame!\n\n") DOOM_TEXT("press a key."), /* QLOADNET */ \
    DOOM_TEXT("do you want to quickload the game named\n\n'%s'?\n\n") DOOM_TEXT("press y or n."), /* QLPROMPT */ \
    DOOM_TEXT("do you want to quickload the game named\n\n'"), /* QLPROMPT_1 */ \
    DOOM_TEXT("'?\n\n") DOOM_TEXT("press y or n."), /* QLPROMPT_2 */ \
    DOOM_TEXT("you haven't picked a quicksave slot yet!\n\n") DOOM_TEXT("press a key."), /* QSAVESPOT */ \
    DOOM_TEXT("quicksave over your game named\n\n'%s'?\n\n") DOOM_TEXT("press y or n."), /* QSPROMPT */ \
    DOOM_TEXT("quicksave over your game named\n\n'"), /* QSPROMPT_1 */ \
    DOOM_TEXT("'?\n\n") DOOM_TEXT("press y or n."), /* QSPROMPT_2 */ \
    DOOM_TEXT("are you sure you want to\nquit this great game?"), /* QUITMSG */ \
    DOOM_TEXT("just leave. when you come\nback, i'll be waiting with a bat."), /* QUITMSG_BAT_ON_RETURN */ \
    DOOM_TEXT("if you leave, i'll make\nthe lord drink my jizz."), /* QUITMSG_BLASPHEMOUS_TAUNT */ \
    DOOM_TEXT("let's beat it -- this is turning\ninto a bloodbath!"), /* QUITMSG_BLOODBATH */ \
    DOOM_TEXT("get outta here and go back\nto your boring programs."), /* QUITMSG_BORING_PROGRAMS */ \
    DOOM_TEXT("if i were your boss, i'd \n deathmatch ya in a minute!"), /* QUITMSG_BOSS_DEATHMATCH */ \
    DOOM_TEXT("don't leave yet -- there's a\ndemon around that corner!"), /* QUITMSG_DEMON_AROUND_CORNER */ \
    DOOM_TEXT("you're trying to say you like dos\nbetter than me, right?"), /* QUITMSG_DOS_PREFERENCE */ \
    DOOM_TEXT("i wouldn't leave if i were you.\ndos is much worse."), /* QUITMSG_DOS_WORSE */ \
    DOOM_TEXT("go ahead and leave. see if i care."), /* QUITMSG_FEIGNED_INDIFFERENCE */ \
    DOOM_TEXT("look, bud. you leave now\nand you forfeit your body count!"), /* QUITMSG_FORFEIT_BODY_COUNT */ \
    DOOM_TEXT("THIS IS NO MESSAGE!\nPage intentionally left blank."), /* QUITMSG_INTERNAL */ \
    DOOM_TEXT("you want to quit?\nthen, thou hast lost an eighth!"), /* QUITMSG_LOST_EIGHTH */ \
    DOOM_TEXT("please don't leave, there's more\ndemons to toast!"), /* QUITMSG_MORE_DEMONS */ \
    DOOM_TEXT("i'd leave: this is just\nmore monsters and levels.\nwhat a load."), /* QUITMSG_MORE_MONSTERS_AND_LEVELS */ \
    DOOM_TEXT("hey, ron! can we say\n'fuck' in the game?"), /* QUITMSG_PROFANITY_ASIDE */ \
    DOOM_TEXT("don't go now, there's a \ndimensional shambler waiting\nat the dos prompt!"), /* QUITMSG_SHAMBLER_AT_PROMPT */ \
    DOOM_TEXT("you're lucky i don't smack\nyou for thinking about leaving."), /* QUITMSG_SMACK_FOR_QUITTING */ \
    DOOM_TEXT("don't quit now! we're \nstill spending your money!"), /* QUITMSG_STILL_SPENDING */ \
    DOOM_TEXT("ya know, next time you come in here\ni'm gonna toast ya."), /* QUITMSG_TOAST_ON_RETURN */ \
    DOOM_TEXT("suck it down, asshole!\nyou're a fucking wimp!"), /* QUITMSG_VULGAR_CHALLENGE */ \
    DOOM_TEXT("fuck you, pussy!\nget the fuck out!"), /* QUITMSG_VULGAR_DISMISSAL */ \
    DOOM_TEXT("you quit and i'll jizz\nin your cystholes!"), /* QUITMSG_VULGAR_THREAT */ \
    DOOM_TEXT("you can't save if you aren't playing!\n\n") DOOM_TEXT("press a key."), /* SAVEDEAD */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("No records yet.")) /* SCOREBOARD_EMPTY */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Name")) /* SCOREBOARD_NAME */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Enter: save   Backspace: erase   Esc: cancel")) /* SCOREBOARD_NAME_KEYS */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("New Record")) /* SCOREBOARD_NEW */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Left/Right: records   Esc: menu")) /* SCOREBOARD_OPEN_MENU */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Score")) /* SCOREBOARD_POINTS */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Up/Down: scroll rankings")) /* SCOREBOARD_SCROLL */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Skill")) /* SCOREBOARD_SKILL */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Time")) /* SCOREBOARD_TIME */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Scoreboard")) /* SCOREBOARD_TITLE */ \
    DOOM_SCOREBOARD_TEXT(DOOM_TEXT("Could not save the record.")) /* SCOREBOARD_WRITE_FAILED */ \
    DOOM_TEXT("Easy"), /* SKILL_EASY */ \
    DOOM_TEXT("Hard"), /* SKILL_HARD */ \
    DOOM_TEXT("Nightmare"), /* SKILL_NIGHTMARE */ \
    DOOM_TEXT("Normal"), /* SKILL_NORMAL */ \
    DOOM_TEXT("Very Hard"), /* SKILL_VERY_HARD */ \
    DOOM_TEXT("inVuln, Str, Inviso, Rad, Allmap, or Lite-amp"), /* STSTR_BEHOLD */ \
    DOOM_TEXT("Power-up Toggled"), /* STSTR_BEHOLDX */ \
    DOOM_TEXT("... doesn't suck - GM"), /* STSTR_CHOPPERS */ \
    DOOM_TEXT("Changing Level..."), /* STSTR_CLEV */ \
    DOOM_TEXT("Degreelessness Mode Off"), /* STSTR_DQDOFF */ \
    DOOM_TEXT("Degreelessness Mode On"), /* STSTR_DQDON */ \
    DOOM_TEXT("Ammo (no keys) Added"), /* STSTR_FAADDED */ \
    DOOM_TEXT("Very Happy Ammo Added"), /* STSTR_KFAADDED */ \
    DOOM_TEXT("Music Change"), /* STSTR_MUS */ \
    DOOM_TEXT("No Clipping Mode OFF"), /* STSTR_NCOFF */ \
    DOOM_TEXT("No Clipping Mode ON"), /* STSTR_NCON */ \
    DOOM_TEXT("IMPOSSIBLE SELECTION"), /* STSTR_NOMUS */ \
    DOOM_TEXT("this is the shareware version of doom.\n\n") DOOM_TEXT("you need to order the entire trilogy.\n\n") DOOM_TEXT("press a key."), /* SWSTRING */ \
    DOOM_TEXT("You've fought your way out of the infested\n") DOOM_TEXT("experimental labs.   It seems that UAC has\n") DOOM_TEXT("once again gulped it down.  With their\n") DOOM_TEXT("high turnover, it must be hard for poor\n") DOOM_TEXT("old UAC to buy corporate health insurance\n") DOOM_TEXT("nowadays..\n") DOOM_TEXT("\n") DOOM_TEXT("Ahead lies the military complex, now\n") DOOM_TEXT("swarming with diseased horrors hot to get\n") DOOM_TEXT("their teeth into you. With luck, the\n") DOOM_TEXT("complex still has some warlike ordnance\n") DOOM_TEXT("laying around."), /* T1TEXT */ \
    DOOM_TEXT("You hear the grinding of heavy machinery\n") DOOM_TEXT("ahead.  You sure hope they're not stamping\n") DOOM_TEXT("out new hellspawn, but you're ready to\n") DOOM_TEXT("ream out a whole herd if you have to.\n") DOOM_TEXT("They might be planning a blood feast, but\n") DOOM_TEXT("you feel about as mean as two thousand\n") DOOM_TEXT("maniacs packed into one mad killer.\n") DOOM_TEXT("\n") DOOM_TEXT("You don't plan to go down easy."), /* T2TEXT */ \
    DOOM_TEXT("The vista opening ahead looks real damn\n") DOOM_TEXT("familiar. Smells familiar, too -- like\n") DOOM_TEXT("fried excrement. You didn't like this\n") DOOM_TEXT("place before, and you sure as hell ain't\n") DOOM_TEXT("planning to like it now. The more you\n") DOOM_TEXT("brood on it, the madder you get.\n") DOOM_TEXT("Hefting your gun, an evil grin trickles\n") DOOM_TEXT("onto your face. Time to take some names."), /* T3TEXT */ \
    DOOM_TEXT("Suddenly, all is silent, from one horizon\n") DOOM_TEXT("to the other. The agonizing echo of Hell\n") DOOM_TEXT("fades away, the nightmare sky turns to\n") DOOM_TEXT("blue, the heaps of monster corpses start \n") DOOM_TEXT("to evaporate along with the evil stench \n") DOOM_TEXT("that filled the air. Jeeze, maybe you've\n") DOOM_TEXT("done it. Have you really won?\n") DOOM_TEXT("\n") DOOM_TEXT("Something rumbles in the distance.\n") DOOM_TEXT("A blue light begins to glow inside the\n") DOOM_TEXT("ruined skull of the demon-spitter."), /* T4TEXT */ \
    DOOM_TEXT("What now? Looks totally different. Kind\n") DOOM_TEXT("of like King Tut's condo. Well,\n") DOOM_TEXT("whatever's here can't be any worse\n") DOOM_TEXT("than usual. Can it?  Or maybe it's best\n") DOOM_TEXT("to let sleeping gods lie.."), /* T5TEXT */ \
    DOOM_TEXT("Time for a vacation. You've burst the\n") DOOM_TEXT("bowels of hell and by golly you're ready\n") DOOM_TEXT("for a break. You mutter to yourself,\n") DOOM_TEXT("Maybe someone else can kick Hell's ass\n") DOOM_TEXT("next time around. Ahead lies a quiet town,\n") DOOM_TEXT("with peaceful flowing water, quaint\n") DOOM_TEXT("buildings, and presumably no Hellspawn.\n") DOOM_TEXT("\n") DOOM_TEXT("As you step off the transport, you hear\n") DOOM_TEXT("the stomp of a cyberdemon's iron shoe."), /* T6TEXT */ \
    DOOM_TEXT("level 1: system control"), /* THUSTR_1 */ \
    DOOM_TEXT("level 10: redemption"), /* THUSTR_10 */ \
    DOOM_TEXT("level 11: storage facility"), /* THUSTR_11 */ \
    DOOM_TEXT("level 12: crater"), /* THUSTR_12 */ \
    DOOM_TEXT("level 13: nukage processing"), /* THUSTR_13 */ \
    DOOM_TEXT("level 14: steel works"), /* THUSTR_14 */ \
    DOOM_TEXT("level 15: dead zone"), /* THUSTR_15 */ \
    DOOM_TEXT("level 16: deepest reaches"), /* THUSTR_16 */ \
    DOOM_TEXT("level 17: processing area"), /* THUSTR_17 */ \
    DOOM_TEXT("level 18: mill"), /* THUSTR_18 */ \
    DOOM_TEXT("level 19: shipping/respawning"), /* THUSTR_19 */ \
    DOOM_TEXT("level 2: human bbq"), /* THUSTR_2 */ \
    DOOM_TEXT("level 20: central processing"), /* THUSTR_20 */ \
    DOOM_TEXT("level 21: administration center"), /* THUSTR_21 */ \
    DOOM_TEXT("level 22: habitat"), /* THUSTR_22 */ \
    DOOM_TEXT("level 23: lunar mining project"), /* THUSTR_23 */ \
    DOOM_TEXT("level 24: quarry"), /* THUSTR_24 */ \
    DOOM_TEXT("level 25: baron's den"), /* THUSTR_25 */ \
    DOOM_TEXT("level 26: ballistyx"), /* THUSTR_26 */ \
    DOOM_TEXT("level 27: mount pain"), /* THUSTR_27 */ \
    DOOM_TEXT("level 28: heck"), /* THUSTR_28 */ \
    DOOM_TEXT("level 29: river styx"), /* THUSTR_29 */ \
    DOOM_TEXT("level 3: power control"), /* THUSTR_3 */ \
    DOOM_TEXT("level 30: last call"), /* THUSTR_30 */ \
    DOOM_TEXT("level 31: pharaoh"), /* THUSTR_31 */ \
    DOOM_TEXT("level 32: caribbean"), /* THUSTR_32 */ \
    DOOM_TEXT("level 4: wormhole"), /* THUSTR_4 */ \
    DOOM_TEXT("level 5: hanger"), /* THUSTR_5 */ \
    DOOM_TEXT("level 6: open season"), /* THUSTR_6 */ \
    DOOM_TEXT("level 7: prison"), /* THUSTR_7 */ \
    DOOM_TEXT("level 8: metal"), /* THUSTR_8 */ \
    DOOM_TEXT("level 9: stronghold"), /* THUSTR_9 */

#define DOOM_LANGUAGE_TABLE \
    { "english", DOOM_TEXT("English"), { DOOM_LANGUAGE_VALUES_0 } }

#endif
