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
//
// $Log:$
//
// DESCRIPTION:
//        DOOM strings, by language.
//
//-----------------------------------------------------------------------------

#ifndef __DSTRINGS__
#define __DSTRINGS__
#include "DOOM.h"
#include "doomdef.h"


#ifdef DOOM_CONFIGURED_LANGUAGES
#include <doom_language_data.h>
#else
#include "doom_language_data.h"
#endif
#include "control_text.h"

const doom_char_t* D_Text(doom_text_id_t id);
const doom_char_t* D_SkillName(skill_t skill);
int D_LanguageIndex(void);
const char* D_LanguageId(void);
const doom_char_t* D_LanguageName(void);
void D_SetLanguage(int index);
void D_LoadLanguage(void);

extern char* doom_language_config;

/* 콘솔, 채팅 전송, 저장 파일의 바이트 문자열은 표시 문구에서 분리한다. */
#define D_DEVSTR "Development mode ON.\n"
#define D_CDROM "CD-ROM Version: default.cfg from c:\\doomdata\n"
#define HUSTR_CHATMACRO1 "I'm ready to kick butt!"
#define HUSTR_CHATMACRO2 "I'm OK."
#define HUSTR_CHATMACRO3 "I'm not looking too good!"
#define HUSTR_CHATMACRO4 "Help!"
#define HUSTR_CHATMACRO5 "You suck!"
#define HUSTR_CHATMACRO6 "Next time, scumbag..."
#define HUSTR_CHATMACRO7 "Come here!"
#define HUSTR_CHATMACRO8 "I'll take care of it."
#define HUSTR_CHATMACRO9 "Yes"
#define HUSTR_CHATMACRO0 "No"
#define HUSTR_KEYGREEN  'g'
#define HUSTR_KEYINDIGO 'i'
#define HUSTR_KEYBROWN  'b'
#define HUSTR_KEYRED    'r'
#define NET_SAVE_DESCRIPTION "NET GAME"

// Misc. other strings.
#define SAVEGAMENAME "doomsav"

//
// File locations,
//  relative to current position.
// Path names are OS-sensitive.
//
#define DEVMAPS "devmaps"
#define DEVDATA "devdata"

// Not done in french?

// QuitDOOM messages
#define NUM_QUITMESSAGES   22


extern const doom_text_id_t endmsg[];


#endif

//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
