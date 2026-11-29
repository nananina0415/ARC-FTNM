// Emacs style mode select   -*- C++ -*- 
//-----------------------------------------------------------------------------
//
// $Id:$
//
// Copyright (C) 1993-1996 by id Software, Inc.
//
// This source is available for distribution and/or modification
// only under the terms of the DOOM Source Code License as
// published by id Software. All rights reserved.
//
// The source is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// FITNESS FOR A PARTICULAR PURPOSE. See the DOOM Source Code License
// for more details.
//
// DESCRIPTION:
//        Printed strings for translation.
//        English language support (default).
//
//-----------------------------------------------------------------------------

#ifndef L_ENGLISH_H
#define L_ENGLISH_H

#define LANGUAGE_NAME DOOM_TEXT("English")



//
// Printed strings for translation
//

#define MENU_M_NGAME DOOM_TEXT("New Game")
#define MENU_M_OPTION DOOM_TEXT("Settings")
#define MENU_M_LOADG DOOM_TEXT("Load Game")
#define MENU_M_SAVEG DOOM_TEXT("Save Game")
#define MENU_M_QUITG DOOM_TEXT("Quit Game")
#define MENU_M_EPI1 DOOM_TEXT("Knee-Deep in the Dead")
#define MENU_M_EPI2 DOOM_TEXT("The Shores of Hell")
#define MENU_M_EPI3 DOOM_TEXT("Inferno")
#define MENU_M_EPI4 DOOM_TEXT("Thy Flesh Consumed")
#define MENU_M_JKILL DOOM_TEXT("I'm Too Young to Die")
#define MENU_M_ROUGH DOOM_TEXT("Hey, Not Too Rough")
#define MENU_M_HURT DOOM_TEXT("Hurt Me Plenty")
#define MENU_M_ULTRA DOOM_TEXT("Ultra-Violence")
#define MENU_M_NMARE DOOM_TEXT("Nightmare!")
#define SKILL_EASY DOOM_TEXT("Easy")
#define SKILL_NORMAL DOOM_TEXT("Normal")
#define SKILL_HARD DOOM_TEXT("Hard")
#define SKILL_VERY_HARD DOOM_TEXT("Very Hard")
#define SKILL_NIGHTMARE DOOM_TEXT("Nightmare")
#define MENU_M_MESSG DOOM_TEXT("Messages")
#define MENU_TXT_CROS DOOM_TEXT("Crosshair")
#define MENU_TXT_ARUN DOOM_TEXT("Always Run")
#define MENU_M_SCRNSZ DOOM_TEXT("Screen Size")
#define MENU_TXT_MOPT DOOM_TEXT("Mouse Settings")
#define MENU_TXT_MMOV DOOM_TEXT("Mouse Move")
#define MENU_M_MSENS DOOM_TEXT("Mouse Sensitivity")
#define MENU_M_SVOL DOOM_TEXT("Sound Volume")
#define MENU_M_SFXVOL DOOM_TEXT("Sound Effects Volume")
#define MENU_M_MUSVOL DOOM_TEXT("Music Volume")
#define MENU_M_NEWG DOOM_TEXT("New Game")
#define MENU_M_SKILL DOOM_TEXT("Choose Difficulty")
#define MENU_M_EPISOD DOOM_TEXT("Choose Episode")
#define MENU_M_OPTTTL DOOM_TEXT("Settings")
#define MENU_M_MSGON DOOM_TEXT("On")
#define MENU_M_MSGOFF DOOM_TEXT("Off")

//
// D_Main.C
//

//
//        M_Menu.C
//
#define QUITMSG DOOM_TEXT("are you sure you want to\nquit this great game?")
#define LOADNET DOOM_TEXT("you can't do load while in a net game!\n\n") PRESSKEY
#define QLOADNET DOOM_TEXT("you can't quickload during a netgame!\n\n") PRESSKEY
#define QSAVESPOT DOOM_TEXT("you haven't picked a quicksave slot yet!\n\n") PRESSKEY
#define SAVEDEAD DOOM_TEXT("you can't save if you aren't playing!\n\n") PRESSKEY
#define QSPROMPT DOOM_TEXT("quicksave over your game named\n\n'%s'?\n\n") PRESSYN
#define QLPROMPT DOOM_TEXT("do you want to quickload the game named\n\n'%s'?\n\n") PRESSYN

#define QSPROMPT_1 DOOM_TEXT("quicksave over your game named\n\n'")
#define QSPROMPT_2 DOOM_TEXT("'?\n\n") PRESSYN
#define QLPROMPT_1 DOOM_TEXT("do you want to quickload the game named\n\n'")
#define QLPROMPT_2 DOOM_TEXT("'?\n\n") PRESSYN

#define NEWGAME \
DOOM_TEXT("you can't start a new game\n")\
DOOM_TEXT("while in a network game.\n\n") PRESSKEY

#define NIGHTMARE \
DOOM_TEXT("are you sure? this skill level\n")\
DOOM_TEXT("isn't even remotely fair.\n\n") PRESSYN

#define SWSTRING \
DOOM_TEXT("this is the shareware version of doom.\n\n")\
DOOM_TEXT("you need to order the entire trilogy.\n\n") PRESSKEY

#define MSGOFF DOOM_TEXT("Messages OFF")
#define MSGON DOOM_TEXT("Messages ON")
#define CROSSOFF DOOM_TEXT("Crosshair OFF")
#define CROSSON DOOM_TEXT("Crosshair ON")
#define ALWAYSRUNOFF DOOM_TEXT("Always run OFF")
#define ALWAYSRUNON DOOM_TEXT("Always run ON")
#define NETEND DOOM_TEXT("you can't end a netgame!\n\n") PRESSKEY
#define ENDGAME DOOM_TEXT("Return to the title screen?\n\n") PRESSYN


#define DETAILHI DOOM_TEXT("High detail")
#define DETAILLO DOOM_TEXT("Low detail")
#define GAMMALVL0 DOOM_TEXT("Gamma correction OFF")
#define GAMMALVL1 DOOM_TEXT("Gamma correction level 1")
#define GAMMALVL2 DOOM_TEXT("Gamma correction level 2")
#define GAMMALVL3 DOOM_TEXT("Gamma correction level 3")
#define GAMMALVL4 DOOM_TEXT("Gamma correction level 4")
#define EMPTYSTRING DOOM_TEXT("empty slot")

//
// P_inter.C
//
#define GOTARMOR    DOOM_TEXT("Picked up the armor.")
#define GOTMEGA     DOOM_TEXT("Picked up the MegaArmor!")
#define GOTHTHBONUS DOOM_TEXT("Picked up a health bonus.")
#define GOTARMBONUS DOOM_TEXT("Picked up an armor bonus.")
#define GOTSTIM     DOOM_TEXT("Picked up a stimpack.")
#define GOTMEDINEED DOOM_TEXT("Picked up a medikit that you REALLY need!")
#define GOTMEDIKIT  DOOM_TEXT("Picked up a medikit.")
#define GOTSUPER    DOOM_TEXT("Supercharge!")

#define GOTBLUECARD DOOM_TEXT("Picked up a blue keycard.")
#define GOTYELWCARD DOOM_TEXT("Picked up a yellow keycard.")
#define GOTREDCARD  DOOM_TEXT("Picked up a red keycard.")
#define GOTBLUESKUL DOOM_TEXT("Picked up a blue skull key.")
#define GOTYELWSKUL DOOM_TEXT("Picked up a yellow skull key.")
#define GOTREDSKULL DOOM_TEXT("Picked up a red skull key.")

#define GOTINVUL    DOOM_TEXT("Invulnerability!")
#define GOTBERSERK  DOOM_TEXT("Berserk!")
#define GOTINVIS    DOOM_TEXT("Partial Invisibility")
#define GOTSUIT     DOOM_TEXT("Radiation Shielding Suit")
#define GOTMAP      DOOM_TEXT("Computer Area Map")
#define GOTVISOR    DOOM_TEXT("Light Amplification Visor")
#define GOTMSPHERE  DOOM_TEXT("MegaSphere!")

#define GOTCLIP     DOOM_TEXT("Picked up a clip.")
#define GOTCLIPBOX  DOOM_TEXT("Picked up a box of bullets.")
#define GOTROCKET   DOOM_TEXT("Picked up a rocket.")
#define GOTROCKBOX  DOOM_TEXT("Picked up a box of rockets.")
#define GOTCELL     DOOM_TEXT("Picked up an energy cell.")
#define GOTCELLBOX  DOOM_TEXT("Picked up an energy cell pack.")
#define GOTSHELLS   DOOM_TEXT("Picked up 4 shotgun shells.")
#define GOTSHELLBOX DOOM_TEXT("Picked up a box of shotgun shells.")
#define GOTBACKPACK DOOM_TEXT("Picked up a backpack full of ammo!")

#define GOTBFG9000  DOOM_TEXT("You got the BFG9000!  Oh, yes.")
#define GOTCHAINGUN DOOM_TEXT("You got the chaingun!")
#define GOTCHAINSAW DOOM_TEXT("A chainsaw!  Find some meat!")
#define GOTLAUNCHER DOOM_TEXT("You got the rocket launcher!")
#define GOTPLASMA   DOOM_TEXT("You got the plasma gun!")
#define GOTSHOTGUN  DOOM_TEXT("You got the shotgun!")
#define GOTSHOTGUN2 DOOM_TEXT("You got the super shotgun!")

//
// P_Doors.C
//
#define PD_BLUEO    DOOM_TEXT("You need a blue key to activate this object")
#define PD_REDO     DOOM_TEXT("You need a red key to activate this object")
#define PD_YELLOWO  DOOM_TEXT("You need a yellow key to activate this object")
#define PD_BLUEK    DOOM_TEXT("You need a blue key to open this door")
#define PD_REDK     DOOM_TEXT("You need a red key to open this door")
#define PD_YELLOWK  DOOM_TEXT("You need a yellow key to open this door")

//
// G_game.C
//
#define GGSAVED     DOOM_TEXT("game saved.")

//
// HU_stuff.C
//
#define HUSTR_MSGU DOOM_TEXT("[Message unsent]")

#define HUSTR_E1M1 DOOM_TEXT("E1M1: Hangar")
#define HUSTR_E1M2 DOOM_TEXT("E1M2: Nuclear Plant")
#define HUSTR_E1M3 DOOM_TEXT("E1M3: Toxin Refinery")
#define HUSTR_E1M4 DOOM_TEXT("E1M4: Command Control")
#define HUSTR_E1M5 DOOM_TEXT("E1M5: Phobos Lab")
#define HUSTR_E1M6 DOOM_TEXT("E1M6: Central Processing")
#define HUSTR_E1M7 DOOM_TEXT("E1M7: Computer Station")
#define HUSTR_E1M8 DOOM_TEXT("E1M8: Phobos Anomaly")
#define HUSTR_E1M9 DOOM_TEXT("E1M9: Military Base")

#define HUSTR_E2M1 DOOM_TEXT("E2M1: Deimos Anomaly")
#define HUSTR_E2M2 DOOM_TEXT("E2M2: Containment Area")
#define HUSTR_E2M3 DOOM_TEXT("E2M3: Refinery")
#define HUSTR_E2M4 DOOM_TEXT("E2M4: Deimos Lab")
#define HUSTR_E2M5 DOOM_TEXT("E2M5: Command Center")
#define HUSTR_E2M6 DOOM_TEXT("E2M6: Halls of the Damned")
#define HUSTR_E2M7 DOOM_TEXT("E2M7: Spawning Vats")
#define HUSTR_E2M8 DOOM_TEXT("E2M8: Tower of Babel")
#define HUSTR_E2M9 DOOM_TEXT("E2M9: Fortress of Mystery")

#define HUSTR_E3M1 DOOM_TEXT("E3M1: Hell Keep")
#define HUSTR_E3M2 DOOM_TEXT("E3M2: Slough of Despair")
#define HUSTR_E3M3 DOOM_TEXT("E3M3: Pandemonium")
#define HUSTR_E3M4 DOOM_TEXT("E3M4: House of Pain")
#define HUSTR_E3M5 DOOM_TEXT("E3M5: Unholy Cathedral")
#define HUSTR_E3M6 DOOM_TEXT("E3M6: Mt. Erebus")
#define HUSTR_E3M7 DOOM_TEXT("E3M7: Limbo")
#define HUSTR_E3M8 DOOM_TEXT("E3M8: Dis")
#define HUSTR_E3M9 DOOM_TEXT("E3M9: Warrens")

#define HUSTR_E4M1 DOOM_TEXT("E4M1: Hell Beneath")
#define HUSTR_E4M2 DOOM_TEXT("E4M2: Perfect Hatred")
#define HUSTR_E4M3 DOOM_TEXT("E4M3: Sever The Wicked")
#define HUSTR_E4M4 DOOM_TEXT("E4M4: Unruly Evil")
#define HUSTR_E4M5 DOOM_TEXT("E4M5: They Will Repent")
#define HUSTR_E4M6 DOOM_TEXT("E4M6: Against Thee Wickedly")
#define HUSTR_E4M7 DOOM_TEXT("E4M7: And Hell Followed")
#define HUSTR_E4M8 DOOM_TEXT("E4M8: Unto The Cruel")
#define HUSTR_E4M9 DOOM_TEXT("E4M9: Fear")

#define HUSTR_1 DOOM_TEXT("level 1: entryway")
#define HUSTR_2 DOOM_TEXT("level 2: underhalls")
#define HUSTR_3 DOOM_TEXT("level 3: the gantlet")
#define HUSTR_4 DOOM_TEXT("level 4: the focus")
#define HUSTR_5 DOOM_TEXT("level 5: the waste tunnels")
#define HUSTR_6 DOOM_TEXT("level 6: the crusher")
#define HUSTR_7 DOOM_TEXT("level 7: dead simple")
#define HUSTR_8 DOOM_TEXT("level 8: tricks and traps")
#define HUSTR_9 DOOM_TEXT("level 9: the pit")
#define HUSTR_10 DOOM_TEXT("level 10: refueling base")
#define HUSTR_11 DOOM_TEXT("level 11: 'o' of destruction!")

#define HUSTR_12 DOOM_TEXT("level 12: the factory")
#define HUSTR_13 DOOM_TEXT("level 13: downtown")
#define HUSTR_14 DOOM_TEXT("level 14: the inmost dens")
#define HUSTR_15 DOOM_TEXT("level 15: industrial zone")
#define HUSTR_16 DOOM_TEXT("level 16: suburbs")
#define HUSTR_17 DOOM_TEXT("level 17: tenements")
#define HUSTR_18 DOOM_TEXT("level 18: the courtyard")
#define HUSTR_19 DOOM_TEXT("level 19: the citadel")
#define HUSTR_20 DOOM_TEXT("level 20: gotcha!")

#define HUSTR_21 DOOM_TEXT("level 21: nirvana")
#define HUSTR_22 DOOM_TEXT("level 22: the catacombs")
#define HUSTR_23 DOOM_TEXT("level 23: barrels o' fun")
#define HUSTR_24 DOOM_TEXT("level 24: the chasm")
#define HUSTR_25 DOOM_TEXT("level 25: bloodfalls")
#define HUSTR_26 DOOM_TEXT("level 26: the abandoned mines")
#define HUSTR_27 DOOM_TEXT("level 27: monster condo")
#define HUSTR_28 DOOM_TEXT("level 28: the spirit world")
#define HUSTR_29 DOOM_TEXT("level 29: the living end")
#define HUSTR_30 DOOM_TEXT("level 30: icon of sin")

#define HUSTR_31 DOOM_TEXT("level 31: wolfenstein")
#define HUSTR_32 DOOM_TEXT("level 32: grosse")

#define PHUSTR_1 DOOM_TEXT("level 1: congo")
#define PHUSTR_2 DOOM_TEXT("level 2: well of souls")
#define PHUSTR_3 DOOM_TEXT("level 3: aztec")
#define PHUSTR_4 DOOM_TEXT("level 4: caged")
#define PHUSTR_5 DOOM_TEXT("level 5: ghost town")
#define PHUSTR_6 DOOM_TEXT("level 6: baron's lair")
#define PHUSTR_7 DOOM_TEXT("level 7: caughtyard")
#define PHUSTR_8 DOOM_TEXT("level 8: realm")
#define PHUSTR_9 DOOM_TEXT("level 9: abattoire")
#define PHUSTR_10 DOOM_TEXT("level 10: onslaught")
#define PHUSTR_11 DOOM_TEXT("level 11: hunted")

#define PHUSTR_12 DOOM_TEXT("level 12: speed")
#define PHUSTR_13 DOOM_TEXT("level 13: the crypt")
#define PHUSTR_14 DOOM_TEXT("level 14: genesis")
#define PHUSTR_15 DOOM_TEXT("level 15: the twilight")
#define PHUSTR_16 DOOM_TEXT("level 16: the omen")
#define PHUSTR_17 DOOM_TEXT("level 17: compound")
#define PHUSTR_18 DOOM_TEXT("level 18: neurosphere")
#define PHUSTR_19 DOOM_TEXT("level 19: nme")
#define PHUSTR_20 DOOM_TEXT("level 20: the death domain")

#define PHUSTR_21 DOOM_TEXT("level 21: slayer")
#define PHUSTR_22 DOOM_TEXT("level 22: impossible mission")
#define PHUSTR_23 DOOM_TEXT("level 23: tombstone")
#define PHUSTR_24 DOOM_TEXT("level 24: the final frontier")
#define PHUSTR_25 DOOM_TEXT("level 25: the temple of darkness")
#define PHUSTR_26 DOOM_TEXT("level 26: bunker")
#define PHUSTR_27 DOOM_TEXT("level 27: anti-christ")
#define PHUSTR_28 DOOM_TEXT("level 28: the sewers")
#define PHUSTR_29 DOOM_TEXT("level 29: odyssey of noises")
#define PHUSTR_30 DOOM_TEXT("level 30: the gateway of hell")

#define PHUSTR_31 DOOM_TEXT("level 31: cyberden")
#define PHUSTR_32 DOOM_TEXT("level 32: go 2 it")

#define THUSTR_1 DOOM_TEXT("level 1: system control")
#define THUSTR_2 DOOM_TEXT("level 2: human bbq")
#define THUSTR_3 DOOM_TEXT("level 3: power control")
#define THUSTR_4 DOOM_TEXT("level 4: wormhole")
#define THUSTR_5 DOOM_TEXT("level 5: hanger")
#define THUSTR_6 DOOM_TEXT("level 6: open season")
#define THUSTR_7 DOOM_TEXT("level 7: prison")
#define THUSTR_8 DOOM_TEXT("level 8: metal")
#define THUSTR_9 DOOM_TEXT("level 9: stronghold")
#define THUSTR_10 DOOM_TEXT("level 10: redemption")
#define THUSTR_11 DOOM_TEXT("level 11: storage facility")

#define THUSTR_12 DOOM_TEXT("level 12: crater")
#define THUSTR_13 DOOM_TEXT("level 13: nukage processing")
#define THUSTR_14 DOOM_TEXT("level 14: steel works")
#define THUSTR_15 DOOM_TEXT("level 15: dead zone")
#define THUSTR_16 DOOM_TEXT("level 16: deepest reaches")
#define THUSTR_17 DOOM_TEXT("level 17: processing area")
#define THUSTR_18 DOOM_TEXT("level 18: mill")
#define THUSTR_19 DOOM_TEXT("level 19: shipping/respawning")
#define THUSTR_20 DOOM_TEXT("level 20: central processing")

#define THUSTR_21 DOOM_TEXT("level 21: administration center")
#define THUSTR_22 DOOM_TEXT("level 22: habitat")
#define THUSTR_23 DOOM_TEXT("level 23: lunar mining project")
#define THUSTR_24 DOOM_TEXT("level 24: quarry")
#define THUSTR_25 DOOM_TEXT("level 25: baron's den")
#define THUSTR_26 DOOM_TEXT("level 26: ballistyx")
#define THUSTR_27 DOOM_TEXT("level 27: mount pain")
#define THUSTR_28 DOOM_TEXT("level 28: heck")
#define THUSTR_29 DOOM_TEXT("level 29: river styx")
#define THUSTR_30 DOOM_TEXT("level 30: last call")

#define THUSTR_31 DOOM_TEXT("level 31: pharaoh")
#define THUSTR_32 DOOM_TEXT("level 32: caribbean")


#define HUSTR_TALKTOSELF1 DOOM_TEXT("You mumble to yourself")
#define HUSTR_TALKTOSELF2 DOOM_TEXT("Who's there?")
#define HUSTR_TALKTOSELF3 DOOM_TEXT("You scare yourself")
#define HUSTR_TALKTOSELF4 DOOM_TEXT("You start to rave")
#define HUSTR_TALKTOSELF5 DOOM_TEXT("You've lost it...")

#define HUSTR_MESSAGESENT DOOM_TEXT("[Message Sent]")

// The following should NOT be changed unless it seems
// just AWFULLY necessary

#define HUSTR_PLRGREEN  DOOM_TEXT("Green: ")
#define HUSTR_PLRINDIGO DOOM_TEXT("Indigo: ")
#define HUSTR_PLRBROWN  DOOM_TEXT("Brown: ")
#define HUSTR_PLRRED    DOOM_TEXT("Red: ")


//
// AM_map.C
//

#define AMSTR_FOLLOWON  DOOM_TEXT("Follow Mode ON")
#define AMSTR_FOLLOWOFF DOOM_TEXT("Follow Mode OFF")

#define AMSTR_GRIDON    DOOM_TEXT("Grid ON")
#define AMSTR_GRIDOFF   DOOM_TEXT("Grid OFF")

#define AMSTR_MARKEDSPOT    DOOM_TEXT("Marked Spot")
#define AMSTR_MARKSCLEARED  DOOM_TEXT("All Marks Cleared")

//
// ST_stuff.C
//

#define STSTR_MUS       DOOM_TEXT("Music Change")
#define STSTR_NOMUS     DOOM_TEXT("IMPOSSIBLE SELECTION")
#define STSTR_DQDON     DOOM_TEXT("Degreelessness Mode On")
#define STSTR_DQDOFF    DOOM_TEXT("Degreelessness Mode Off")

#define STSTR_KFAADDED  DOOM_TEXT("Very Happy Ammo Added")
#define STSTR_FAADDED   DOOM_TEXT("Ammo (no keys) Added")

#define STSTR_NCON      DOOM_TEXT("No Clipping Mode ON")
#define STSTR_NCOFF     DOOM_TEXT("No Clipping Mode OFF")

#define STSTR_BEHOLD    DOOM_TEXT("inVuln, Str, Inviso, Rad, Allmap, or Lite-amp")
#define STSTR_BEHOLDX   DOOM_TEXT("Power-up Toggled")

#define STSTR_CHOPPERS  DOOM_TEXT("... doesn't suck - GM")
#define STSTR_CLEV      DOOM_TEXT("Changing Level...")

//
// F_Finale.C
//
#define E1TEXT \
DOOM_TEXT("Once you beat the big badasses and\n")\
DOOM_TEXT("clean out the moon base you're supposed\n")\
DOOM_TEXT("to win, aren't you? Aren't you? Where's\n")\
DOOM_TEXT("your fat reward and ticket home? What\n")\
DOOM_TEXT("the hell is this? It's not supposed to\n")\
DOOM_TEXT("end this way!\n")\
DOOM_TEXT("\n") \
DOOM_TEXT("It stinks like rotten meat, but looks\n")\
DOOM_TEXT("like the lost Deimos base.  Looks like\n")\
DOOM_TEXT("you're stuck on The Shores of Hell.\n")\
DOOM_TEXT("The only way out is through.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("To continue the DOOM experience, play\n")\
DOOM_TEXT("The Shores of Hell and its amazing\n")\
DOOM_TEXT("sequel, Inferno!\n")


#define E2TEXT \
DOOM_TEXT("You've done it! The hideous cyber-\n")\
DOOM_TEXT("demon lord that ruled the lost Deimos\n")\
DOOM_TEXT("moon base has been slain and you\n")\
DOOM_TEXT("are triumphant! But ... where are\n")\
DOOM_TEXT("you? You clamber to the edge of the\n")\
DOOM_TEXT("moon and look down to see the awful\n")\
DOOM_TEXT("truth.\n") \
DOOM_TEXT("\n")\
DOOM_TEXT("Deimos floats above Hell itself!\n")\
DOOM_TEXT("You've never heard of anyone escaping\n")\
DOOM_TEXT("from Hell, but you'll make the bastards\n")\
DOOM_TEXT("sorry they ever heard of you! Quickly,\n")\
DOOM_TEXT("you rappel down to  the surface of\n")\
DOOM_TEXT("Hell.\n")\
DOOM_TEXT("\n") \
DOOM_TEXT("Now, it's on to the final chapter of\n")\
DOOM_TEXT("DOOM! -- Inferno.")


#define E3TEXT \
DOOM_TEXT("The loathsome spiderdemon that\n")\
DOOM_TEXT("masterminded the invasion of the moon\n")\
DOOM_TEXT("bases and caused so much death has had\n")\
DOOM_TEXT("its ass kicked for all time.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("A hidden doorway opens and you enter.\n")\
DOOM_TEXT("You've proven too tough for Hell to\n")\
DOOM_TEXT("contain, and now Hell at last plays\n")\
DOOM_TEXT("fair -- for you emerge from the door\n")\
DOOM_TEXT("to see the green fields of Earth!\n")\
DOOM_TEXT("Home at last.\n") \
DOOM_TEXT("\n")\
DOOM_TEXT("You wonder what's been happening on\n")\
DOOM_TEXT("Earth while you were battling evil\n")\
DOOM_TEXT("unleashed. It's good that no Hell-\n")\
DOOM_TEXT("spawn could have come through that\n")\
DOOM_TEXT("door with you ...")


#define E4TEXT \
DOOM_TEXT("the spider mastermind must have sent forth\n")\
DOOM_TEXT("its legions of hellspawn before your\n")\
DOOM_TEXT("final confrontation with that terrible\n")\
DOOM_TEXT("beast from hell.  but you stepped forward\n")\
DOOM_TEXT("and brought forth eternal damnation and\n")\
DOOM_TEXT("suffering upon the horde as a true hero\n")\
DOOM_TEXT("would in the face of something so evil.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("besides, someone was gonna pay for what\n")\
DOOM_TEXT("happened to daisy, your pet rabbit.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("but now, you see spread before you more\n")\
DOOM_TEXT("potential pain and gibbitude as a nation\n")\
DOOM_TEXT("of demons run amok among our cities.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("next stop, hell on earth!")


// after level 6, put this:
#define C1TEXT \
DOOM_TEXT("YOU HAVE ENTERED DEEPLY INTO THE INFESTED\n") \
DOOM_TEXT("STARPORT. BUT SOMETHING IS WRONG. THE\n") \
DOOM_TEXT("MONSTERS HAVE BROUGHT THEIR OWN REALITY\n") \
DOOM_TEXT("WITH THEM, AND THE STARPORT'S TECHNOLOGY\n") \
DOOM_TEXT("IS BEING SUBVERTED BY THEIR PRESENCE.\n") \
DOOM_TEXT("\n")\
DOOM_TEXT("AHEAD, YOU SEE AN OUTPOST OF HELL, A\n") \
DOOM_TEXT("FORTIFIED ZONE. IF YOU CAN GET PAST IT,\n") \
DOOM_TEXT("YOU CAN PENETRATE INTO THE HAUNTED HEART\n") \
DOOM_TEXT("OF THE STARBASE AND FIND THE CONTROLLING\n") \
DOOM_TEXT("SWITCH WHICH HOLDS EARTH'S POPULATION\n") \
DOOM_TEXT("HOSTAGE.")

// After level 11, put this:
#define C2TEXT \
DOOM_TEXT("YOU HAVE WON! YOUR VICTORY HAS ENABLED\n") \
DOOM_TEXT("HUMANKIND TO EVACUATE EARTH AND ESCAPE\n")\
DOOM_TEXT("THE NIGHTMARE.  NOW YOU ARE THE ONLY\n")\
DOOM_TEXT("HUMAN LEFT ON THE FACE OF THE PLANET.\n")\
DOOM_TEXT("CANNIBAL MUTATIONS, CARNIVOROUS ALIENS,\n")\
DOOM_TEXT("AND EVIL SPIRITS ARE YOUR ONLY NEIGHBORS.\n")\
DOOM_TEXT("YOU SIT BACK AND WAIT FOR DEATH, CONTENT\n")\
DOOM_TEXT("THAT YOU HAVE SAVED YOUR SPECIES.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("BUT THEN, EARTH CONTROL BEAMS DOWN A\n")\
DOOM_TEXT("MESSAGE FROM SPACE: \"SENSORS HAVE LOCATED\n")\
DOOM_TEXT("THE SOURCE OF THE ALIEN INVASION. IF YOU\n")\
DOOM_TEXT("GO THERE, YOU MAY BE ABLE TO BLOCK THEIR\n")\
DOOM_TEXT("ENTRY.  THE ALIEN BASE IS IN THE HEART OF\n")\
DOOM_TEXT("YOUR OWN HOME CITY, NOT FAR FROM THE\n")\
DOOM_TEXT("STARPORT.\" SLOWLY AND PAINFULLY YOU GET\n")\
DOOM_TEXT("UP AND RETURN TO THE FRAY.")


// After level 20, put this:
#define C3TEXT \
DOOM_TEXT("YOU ARE AT THE CORRUPT HEART OF THE CITY,\n")\
DOOM_TEXT("SURROUNDED BY THE CORPSES OF YOUR ENEMIES.\n")\
DOOM_TEXT("YOU SEE NO WAY TO DESTROY THE CREATURES'\n")\
DOOM_TEXT("ENTRYWAY ON THIS SIDE, SO YOU CLENCH YOUR\n")\
DOOM_TEXT("TEETH AND PLUNGE THROUGH IT.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("THERE MUST BE A WAY TO CLOSE IT ON THE\n")\
DOOM_TEXT("OTHER SIDE. WHAT DO YOU CARE IF YOU'VE\n")\
DOOM_TEXT("GOT TO GO THROUGH HELL TO GET TO IT?")


// After level 29, put this:
#define C4TEXT \
DOOM_TEXT("THE HORRENDOUS VISAGE OF THE BIGGEST\n")\
DOOM_TEXT("DEMON YOU'VE EVER SEEN CRUMBLES BEFORE\n")\
DOOM_TEXT("YOU, AFTER YOU PUMP YOUR ROCKETS INTO\n")\
DOOM_TEXT("HIS EXPOSED BRAIN. THE MONSTER SHRIVELS\n")\
DOOM_TEXT("UP AND DIES, ITS THRASHING LIMBS\n")\
DOOM_TEXT("DEVASTATING UNTOLD MILES OF HELL'S\n")\
DOOM_TEXT("SURFACE.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("YOU'VE DONE IT. THE INVASION IS OVER.\n")\
DOOM_TEXT("EARTH IS SAVED. HELL IS A WRECK. YOU\n")\
DOOM_TEXT("WONDER WHERE BAD FOLKS WILL GO WHEN THEY\n")\
DOOM_TEXT("DIE, NOW. WIPING THE SWEAT FROM YOUR\n")\
DOOM_TEXT("FOREHEAD YOU BEGIN THE LONG TREK BACK\n")\
DOOM_TEXT("HOME. REBUILDING EARTH OUGHT TO BE A\n")\
DOOM_TEXT("LOT MORE FUN THAN RUINING IT WAS.\n")



// Before level 31, put this:
#define C5TEXT \
DOOM_TEXT("CONGRATULATIONS, YOU'VE FOUND THE SECRET\n")\
DOOM_TEXT("LEVEL! LOOKS LIKE IT'S BEEN BUILT BY\n")\
DOOM_TEXT("HUMANS, RATHER THAN DEMONS. YOU WONDER\n")\
DOOM_TEXT("WHO THE INMATES OF THIS CORNER OF HELL\n")\
DOOM_TEXT("WILL BE.")


// Before level 32, put this:
#define C6TEXT \
DOOM_TEXT("CONGRATULATIONS, YOU'VE FOUND THE\n")\
DOOM_TEXT("SUPER SECRET LEVEL!  YOU'D BETTER\n")\
DOOM_TEXT("BLAZE THROUGH THIS ONE!\n")


// after map 06        
#define P1TEXT  \
DOOM_TEXT("You gloat over the steaming carcass of the\n")\
DOOM_TEXT("Guardian.  With its death, you've wrested\n")\
DOOM_TEXT("the Accelerator from the stinking claws\n")\
DOOM_TEXT("of Hell.  You relax and glance around the\n")\
DOOM_TEXT("room.  Damn!  There was supposed to be at\n")\
DOOM_TEXT("least one working prototype, but you can't\n")\
DOOM_TEXT("see it. The demons must have taken it.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("You must find the prototype, or all your\n")\
DOOM_TEXT("struggles will have been wasted. Keep\n")\
DOOM_TEXT("moving, keep fighting, keep killing.\n")\
DOOM_TEXT("Oh yes, keep living, too.")


// after map 11
#define P2TEXT \
DOOM_TEXT("Even the deadly Arch-Vile labyrinth could\n")\
DOOM_TEXT("not stop you, and you've gotten to the\n")\
DOOM_TEXT("prototype Accelerator which is soon\n")\
DOOM_TEXT("efficiently and permanently deactivated.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("You're good at that kind of thing.")


// after map 20
#define P3TEXT \
DOOM_TEXT("You've bashed and battered your way into\n")\
DOOM_TEXT("the heart of the devil-hive.  Time for a\n")\
DOOM_TEXT("Search-and-Destroy mission, aimed at the\n")\
DOOM_TEXT("Gatekeeper, whose foul offspring is\n")\
DOOM_TEXT("cascading to Earth.  Yeah, he's bad. But\n")\
DOOM_TEXT("you know who's worse!\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("Grinning evilly, you check your gear, and\n")\
DOOM_TEXT("get ready to give the bastard a little Hell\n")\
DOOM_TEXT("of your own making!")

// after map 30
#define P4TEXT \
DOOM_TEXT("The Gatekeeper's evil face is splattered\n")\
DOOM_TEXT("all over the place.  As its tattered corpse\n")\
DOOM_TEXT("collapses, an inverted Gate forms and\n")\
DOOM_TEXT("sucks down the shards of the last\n")\
DOOM_TEXT("prototype Accelerator, not to mention the\n")\
DOOM_TEXT("few remaining demons.  You're done. Hell\n")\
DOOM_TEXT("has gone back to pounding bad dead folks \n")\
DOOM_TEXT("instead of good live ones.  Remember to\n")\
DOOM_TEXT("tell your grandkids to put a rocket\n")\
DOOM_TEXT("launcher in your coffin. If you go to Hell\n")\
DOOM_TEXT("when you die, you'll need it for some\n")\
DOOM_TEXT("final cleaning-up ...")

// before map 31
#define P5TEXT \
DOOM_TEXT("You've found the second-hardest level we\n")\
DOOM_TEXT("got. Hope you have a saved game a level or\n")\
DOOM_TEXT("two previous.  If not, be prepared to die\n")\
DOOM_TEXT("aplenty. For master marines only.")

// before map 32
#define P6TEXT \
DOOM_TEXT("Betcha wondered just what WAS the hardest\n")\
DOOM_TEXT("level we had ready for ya?  Now you know.\n")\
DOOM_TEXT("No one gets out alive.")


#define T1TEXT \
DOOM_TEXT("You've fought your way out of the infested\n")\
DOOM_TEXT("experimental labs.   It seems that UAC has\n")\
DOOM_TEXT("once again gulped it down.  With their\n")\
DOOM_TEXT("high turnover, it must be hard for poor\n")\
DOOM_TEXT("old UAC to buy corporate health insurance\n")\
DOOM_TEXT("nowadays..\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("Ahead lies the military complex, now\n")\
DOOM_TEXT("swarming with diseased horrors hot to get\n")\
DOOM_TEXT("their teeth into you. With luck, the\n")\
DOOM_TEXT("complex still has some warlike ordnance\n")\
DOOM_TEXT("laying around.")


#define T2TEXT \
DOOM_TEXT("You hear the grinding of heavy machinery\n")\
DOOM_TEXT("ahead.  You sure hope they're not stamping\n")\
DOOM_TEXT("out new hellspawn, but you're ready to\n")\
DOOM_TEXT("ream out a whole herd if you have to.\n")\
DOOM_TEXT("They might be planning a blood feast, but\n")\
DOOM_TEXT("you feel about as mean as two thousand\n")\
DOOM_TEXT("maniacs packed into one mad killer.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("You don't plan to go down easy.")


#define T3TEXT \
DOOM_TEXT("The vista opening ahead looks real damn\n")\
DOOM_TEXT("familiar. Smells familiar, too -- like\n")\
DOOM_TEXT("fried excrement. You didn't like this\n")\
DOOM_TEXT("place before, and you sure as hell ain't\n")\
DOOM_TEXT("planning to like it now. The more you\n")\
DOOM_TEXT("brood on it, the madder you get.\n")\
DOOM_TEXT("Hefting your gun, an evil grin trickles\n")\
DOOM_TEXT("onto your face. Time to take some names.")

#define T4TEXT \
DOOM_TEXT("Suddenly, all is silent, from one horizon\n")\
DOOM_TEXT("to the other. The agonizing echo of Hell\n")\
DOOM_TEXT("fades away, the nightmare sky turns to\n")\
DOOM_TEXT("blue, the heaps of monster corpses start \n")\
DOOM_TEXT("to evaporate along with the evil stench \n")\
DOOM_TEXT("that filled the air. Jeeze, maybe you've\n")\
DOOM_TEXT("done it. Have you really won?\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("Something rumbles in the distance.\n")\
DOOM_TEXT("A blue light begins to glow inside the\n")\
DOOM_TEXT("ruined skull of the demon-spitter.")


#define T5TEXT \
DOOM_TEXT("What now? Looks totally different. Kind\n")\
DOOM_TEXT("of like King Tut's condo. Well,\n")\
DOOM_TEXT("whatever's here can't be any worse\n")\
DOOM_TEXT("than usual. Can it?  Or maybe it's best\n")\
DOOM_TEXT("to let sleeping gods lie..")


#define T6TEXT \
DOOM_TEXT("Time for a vacation. You've burst the\n")\
DOOM_TEXT("bowels of hell and by golly you're ready\n")\
DOOM_TEXT("for a break. You mutter to yourself,\n")\
DOOM_TEXT("Maybe someone else can kick Hell's ass\n")\
DOOM_TEXT("next time around. Ahead lies a quiet town,\n")\
DOOM_TEXT("with peaceful flowing water, quaint\n")\
DOOM_TEXT("buildings, and presumably no Hellspawn.\n")\
DOOM_TEXT("\n")\
DOOM_TEXT("As you step off the transport, you hear\n")\
DOOM_TEXT("the stomp of a cyberdemon's iron shoe.")


//
// Character cast strings F_FINALE.C
//
#define CC_ZOMBIE   DOOM_TEXT("ZOMBIEMAN")
#define CC_SHOTGUN  DOOM_TEXT("SHOTGUN GUY")
#define CC_HEAVY    DOOM_TEXT("HEAVY WEAPON DUDE")
#define CC_IMP      DOOM_TEXT("IMP")
#define CC_DEMON    DOOM_TEXT("DEMON")
#define CC_LOST     DOOM_TEXT("LOST SOUL")
#define CC_CACO     DOOM_TEXT("CACODEMON")
#define CC_HELL     DOOM_TEXT("HELL KNIGHT")
#define CC_BARON    DOOM_TEXT("BARON OF HELL")
#define CC_ARACH    DOOM_TEXT("ARACHNOTRON")
#define CC_PAIN     DOOM_TEXT("PAIN ELEMENTAL")
#define CC_REVEN    DOOM_TEXT("REVENANT")
#define CC_MANCU    DOOM_TEXT("MANCUBUS")
#define CC_ARCH     DOOM_TEXT("ARCH-VILE")
#define CC_SPIDER   DOOM_TEXT("THE SPIDER MASTERMIND")
#define CC_CYBER    DOOM_TEXT("THE CYBERDEMON")
#define CC_HERO     DOOM_TEXT("OUR HERO")

/* 원격 플레이어가 접속을 종료했을 때 표시하는 HUD 알림입니다. 플레이어 번호는 바이트 오프셋 7에 있습니다. */
#define NETMSG_PLAYER_LEFT DOOM_TEXT("Player 1 left the game")

/* 플레이어의 전진 이동량이 터보 기준을 넘으면 HUD의 플레이어 이름 뒤에 붙는 문구입니다. */
#define HUSTR_PLAYER_TURBO_SUFFIX DOOM_TEXT(" is turbo!")

/* 이름이 지정되지 않은 네트워크 게임 저장에 쓰는 기본 설명입니다. */

/* 기본 레벨 이름 목록의 추가 에피소드 슬롯에 쓰는 자동 지도 임시 제목입니다. */
#define HUSTR_NEWLEVEL DOOM_TEXT("NEWLEVEL")

/* 스크린샷 루틴이 PCX 파일을 기록한 뒤 표시하는 HUD 알림입니다. */
#define HUSTR_SCREENSHOT_TAKEN DOOM_TEXT("screen shot")

/* 플레이어가 비밀 구역에 처음 들어갔을 때 표시하는 HUD 알림입니다. */
#define HUSTR_SECRET_FOUND DOOM_TEXT("A secret is revealed!")

/* 남아서 악마를 더 물리치자고 권하는 종료 확인 문구입니다. */
#define QUITMSG_MORE_DEMONS DOOM_TEXT("please don't leave, there's more\ndemons to toast!")

/* 전투가 피바다가 되니 물러나자고 제안하는 종료 확인 문구입니다. */
#define QUITMSG_BLOODBATH DOOM_TEXT("let's beat it -- this is turning\ninto a bloodbath!")

/* 게임을 계속하는 것보다 DOS로 돌아가는 게 더 나쁘다고 농담하는 종료 확인 문구입니다. */
#define QUITMSG_DOS_WORSE DOOM_TEXT("i wouldn't leave if i were you.\ndos is much worse.")

/* 플레이어가 게임보다 DOS를 더 좋아한다고 놀리는 종료 확인 문구입니다. */
#define QUITMSG_DOS_PREFERENCE DOOM_TEXT("you're trying to say you like dos\nbetter than me, right?")

/* 모퉁이 너머에 악마가 기다린다고 경고하는 종료 확인 문구입니다. */
#define QUITMSG_DEMON_AROUND_CORNER DOOM_TEXT("don't leave yet -- there's a\ndemon around that corner!")

/* 다음에 돌아오면 가만두지 않겠다고 도발하는 종료 확인 문구입니다. */
#define QUITMSG_TOAST_ON_RETURN DOOM_TEXT("ya know, next time you come in here\ni'm gonna toast ya.")

/* 떠나도 신경 쓰지 않는 척하며 플레이어를 도발하는 종료 확인 문구입니다. */
#define QUITMSG_FEIGNED_INDIFFERENCE DOOM_TEXT("go ahead and leave. see if i care.")

/* 떠나면 8분의 1을 잃는다고 말하는 종료 확인 문구입니다. */
#define QUITMSG_LOST_EIGHTH DOOM_TEXT("you want to quit?\nthen, thou hast lost an eighth!")

/* DOS 프롬프트에 차원 샴블러가 기다린다고 경고하는 종료 확인 문구입니다. */
#define QUITMSG_SHAMBLER_AT_PROMPT DOOM_TEXT("don't go now, there's a \ndimensional shambler waiting\nat the dos prompt!")

/* 플레이어가 돌아갈 프로그램이 지루하다고 비꼬는 종료 확인 문구입니다. */
#define QUITMSG_BORING_PROGRAMS DOOM_TEXT("get outta here and go back\nto your boring programs.")

/* 플레이어의 상사가 데스매치에 도전한다는 가정으로 도발하는 종료 확인 문구입니다. */
#define QUITMSG_BOSS_DEATHMATCH DOOM_TEXT("if i were your boss, i'd \n deathmatch ya in a minute!")

/* 떠나면 처치 기록을 잃는다고 경고하는 종료 확인 문구입니다. */
#define QUITMSG_FORFEIT_BODY_COUNT DOOM_TEXT("look, bud. you leave now\nand you forfeit your body count!")

/* 다시 돌아오면 방망이를 들고 기다리겠다고 위협하는 종료 확인 문구입니다. */
#define QUITMSG_BAT_ON_RETURN DOOM_TEXT("just leave. when you come\nback, i'll be waiting with a bat.")

/* 종료를 생각한 플레이어를 때리겠다고 위협하는 종료 확인 문구입니다. */
#define QUITMSG_SMACK_FOR_QUITTING DOOM_TEXT("you're lucky i don't smack\nyou for thinking about leaving.")

/* 플레이어를 모욕하며 나가라고 하는 종료 확인 문구입니다. */
#define QUITMSG_VULGAR_DISMISSAL DOOM_TEXT("fuck you, pussy!\nget the fuck out!")

/* 떠나는 플레이어에게 노골적인 성적 위협을 하는 종료 확인 문구입니다. */
#define QUITMSG_VULGAR_THREAT DOOM_TEXT("you quit and i'll jizz\nin your cystholes!")

/* 떠나는 플레이어에게 종교적 소재를 섞은 노골적인 성적 조롱을 하는 종료 확인 문구입니다. */
#define QUITMSG_BLASPHEMOUS_TAUNT DOOM_TEXT("if you leave, i'll make\nthe lord drink my jizz.")

/* 게임에서 욕설을 써도 되는지 묻는 방백 형식의 종료 확인 문구입니다. */
#define QUITMSG_PROFANITY_ASIDE DOOM_TEXT("hey, ron! can we say\n'fuck' in the game?")

/* 괴물과 레벨이 더 있을 뿐이라며 게임을 깎아내리는 종료 확인 문구입니다. */
#define QUITMSG_MORE_MONSTERS_AND_LEVELS DOOM_TEXT("i'd leave: this is just\nmore monsters and levels.\nwhat a load.")

/* 떠나는 플레이어를 겁쟁이라고 욕하는 종료 확인 문구입니다. */
#define QUITMSG_VULGAR_CHALLENGE DOOM_TEXT("suck it down, asshole!\nyou're a fucking wimp!")

#define QUITMSG_STILL_SPENDING DOOM_TEXT("don't quit now! we're \nstill spending your money!")
#define QUITMSG_INTERNAL DOOM_TEXT("THIS IS NO MESSAGE!\nPage intentionally left blank.")
#define MENU_LANGUAGE DOOM_TEXT("Language")
#define SCOREBOARD_TITLE DOOM_TEXT("Scoreboard")
#define SCOREBOARD_NAME DOOM_TEXT("Name")
#define SCOREBOARD_TIME DOOM_TEXT("Time")
#define SCOREBOARD_SKILL DOOM_TEXT("Skill")
#define SCOREBOARD_POINTS DOOM_TEXT("Score")
#define SCOREBOARD_SCROLL DOOM_TEXT("Up/Down: scroll rankings")
#define SCOREBOARD_EMPTY DOOM_TEXT("No records yet.")
#define SCOREBOARD_NEW DOOM_TEXT("New Record")
#define SCOREBOARD_WRITE_FAILED DOOM_TEXT("Could not save the record.")

#endif

//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
