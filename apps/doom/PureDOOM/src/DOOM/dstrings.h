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


// All important printed strings.
// Language selection (message strings).
// Use -DFRENCH etc.

#if defined(FRENCH) && !defined(DOOM_LANGUAGE_KOREAN)
// 단일 헤더 생성기는 아래 공백 두 칸으로 프랑스어 헤더를 의존성 목록에서 제외한다.
#include  "d_french.h"
#endif
#include "l_english.h"
#include "l_korean.h"
#include "l_controls.h"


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


extern const doom_char_t* endmsg[];


#endif

//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
