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


typedef struct
{
    const char* id;
    const doom_char_t* name;
    const doom_char_t* strings[TXT_COUNT];
} doom_language_t;

static const doom_language_t doom_languages[] = { DOOM_LANGUAGE_TABLE };
static int doom_language_index;
char* doom_language_config;

const doom_char_t* D_Text(doom_text_id_t id)
{
    if (id == TXT_NONE)
        return DOOM_TEXT("");

    const doom_char_t* text = doom_languages[doom_language_index].strings[id];
    return text ? text : doom_languages[0].strings[id];
}

int D_LanguageIndex(void)
{
    return doom_language_index;
}

const char* D_LanguageId(void)
{
    return doom_languages[doom_language_index].id;
}

const doom_char_t* D_SkillName(skill_t skill)
{
    static const doom_text_id_t labels[] = {
        TXT_SKILL_EASY, TXT_SKILL_NORMAL, TXT_SKILL_HARD, TXT_SKILL_VERY_HARD, TXT_SKILL_NIGHTMARE
    };
    return (unsigned)skill < sizeof(labels) / sizeof(labels[0]) ? D_Text(labels[skill]) : D_Text(TXT_NONE);
}

const doom_char_t* D_LanguageName(void)
{
    return doom_languages[doom_language_index].name;
}

void D_SetLanguage(int index)
{
    doom_language_index = index;
    doom_language_config = (char*)doom_languages[index].id;
}

void D_LoadLanguage(void)
{
    if (doom_language_config)
    {
        for (int i = 0; i < DOOM_LANGUAGE_COUNT; ++i)
            if (!doom_strcmp(doom_languages[i].id, doom_language_config))
            {
                D_SetLanguage(i);
                return;
            }
    }
    D_SetLanguage(0);
}

const doom_text_id_t endmsg[NUM_QUITMESSAGES + 1] =
{
    // DOOM1
    TXT_QUITMSG,
    TXT_QUITMSG_MORE_DEMONS,
    TXT_QUITMSG_BLOODBATH,
    TXT_QUITMSG_DOS_WORSE,
    TXT_QUITMSG_DOS_PREFERENCE,
    TXT_QUITMSG_DEMON_AROUND_CORNER,
    TXT_QUITMSG_TOAST_ON_RETURN,
    TXT_QUITMSG_FEIGNED_INDIFFERENCE,

    // QuitDOOM II messages
    TXT_QUITMSG_LOST_EIGHTH,
    TXT_QUITMSG_SHAMBLER_AT_PROMPT,
    TXT_QUITMSG_BORING_PROGRAMS,
    TXT_QUITMSG_BOSS_DEATHMATCH,
    TXT_QUITMSG_FORFEIT_BODY_COUNT,
    TXT_QUITMSG_BAT_ON_RETURN,
    TXT_QUITMSG_SMACK_FOR_QUITTING,

    // FinalDOOM?
    TXT_QUITMSG_VULGAR_DISMISSAL,
    TXT_QUITMSG_VULGAR_THREAT,
    TXT_QUITMSG_BLASPHEMOUS_TAUNT,
    TXT_QUITMSG_PROFANITY_ASIDE,
    TXT_QUITMSG_MORE_MONSTERS_AND_LEVELS,
    TXT_QUITMSG_VULGAR_CHALLENGE,
    TXT_QUITMSG_STILL_SPENDING,

    // Internal debug. Different style, too.
    TXT_QUITMSG_INTERNAL
};
