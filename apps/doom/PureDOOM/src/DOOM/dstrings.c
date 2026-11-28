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
// $Log:$
//
// DESCRIPTION:
//        Globally defined strings.
// 
//-----------------------------------------------------------------------------


#include "doom_config.h"
#include "dstrings.h"


const doom_char_t* endmsg[NUM_QUITMESSAGES + 1] =
{
    // DOOM1
    QUITMSG,
    QUITMSG_MORE_DEMONS,
    QUITMSG_BLOODBATH,
    QUITMSG_DOS_WORSE,
    QUITMSG_DOS_PREFERENCE,
    QUITMSG_DEMON_AROUND_CORNER,
    QUITMSG_TOAST_ON_RETURN,
    QUITMSG_FEIGNED_INDIFFERENCE,

    // QuitDOOM II messages
    QUITMSG_LOST_EIGHTH,
    QUITMSG_SHAMBLER_AT_PROMPT,
    QUITMSG_BORING_PROGRAMS,
    QUITMSG_BOSS_DEATHMATCH,
    QUITMSG_FORFEIT_BODY_COUNT,
    QUITMSG_BAT_ON_RETURN,
    QUITMSG_SMACK_FOR_QUITTING,

    // FinalDOOM?
    QUITMSG_VULGAR_DISMISSAL,
    QUITMSG_VULGAR_THREAT,
    QUITMSG_BLASPHEMOUS_TAUNT,
    QUITMSG_PROFANITY_ASIDE,
    QUITMSG_MORE_MONSTERS_AND_LEVELS,
    QUITMSG_VULGAR_CHALLENGE,
    DOOM_TEXT("don't quit now! we're \nstill spending your money!"),

    // Internal debug. Different style, too.
    DOOM_TEXT("THIS IS NO MESSAGE!\nPage intentionally left blank.")
};
