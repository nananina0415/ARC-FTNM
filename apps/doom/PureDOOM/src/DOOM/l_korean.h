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
//        한국어 문구.
//
//-----------------------------------------------------------------------------

#if !defined(L_KOREAN_H) && defined(DOOM_LANGUAGE_KOREAN)
#define L_KOREAN_H

#ifndef DOOM_USE_VGA_SIZE
#error "DOOM_LANGUAGE_KOREAN requires DOOM_USE_VGA_SIZE"
#endif

//
#define KOREAN_MENU_LABELS \
    {"M_NGAME", DOOM_TEXT("새 게임")}, \
    {"M_OPTION", DOOM_TEXT("설정")}, \
    {"M_LOADG", DOOM_TEXT("불러오기")}, \
    {"M_SAVEG", DOOM_TEXT("저장하기")}, \
    {"M_RDTHIS", DOOM_TEXT("도움말")}, \
    {"M_QUITG", DOOM_TEXT("게임 종료")}, \
    {"M_EPI1", DOOM_TEXT("죽은 자들의 무릎까지")}, \
    {"M_EPI2", DOOM_TEXT("지옥의 해안")}, \
    {"M_EPI3", DOOM_TEXT("불지옥")}, \
    {"M_EPI4", DOOM_TEXT("그대의 육체를 삼키리라")}, \
    {"M_JKILL", DOOM_TEXT("살살 해 주세요")}, \
    {"M_ROUGH", DOOM_TEXT("봐주지 마세요")}, \
    {"M_HURT", DOOM_TEXT("아프게 해 주세요")}, \
    {"M_ULTRA", DOOM_TEXT("극한의 폭력")}, \
    {"M_NMARE", DOOM_TEXT("악몽")}, \
    {"M_ENDGAM", DOOM_TEXT("게임 끝내기")}, \
    {"M_MESSG", DOOM_TEXT("메시지")}, \
    {"TXT_CROS", DOOM_TEXT("조준점")}, \
    {"TXT_ARUN", DOOM_TEXT("항상 달리기")}, \
    {"M_SCRNSZ", DOOM_TEXT("화면 크기")}, \
    {"TXT_MOPT", DOOM_TEXT("마우스 설정")}, \
    {"TXT_MMOV", DOOM_TEXT("마우스로 이동")}, \
    {"M_MSENS", DOOM_TEXT("마우스 감도")}, \
    {"M_SVOL", DOOM_TEXT("음량 설정")}, \
    {"M_SFXVOL", DOOM_TEXT("효과음 음량")}, \
    {"M_MUSVOL", DOOM_TEXT("음악 음량")}, \
    {"M_NEWG", DOOM_TEXT("새 게임")}, \
    {"M_SKILL", DOOM_TEXT("난이도 선택")}, \
    {"M_EPISOD", DOOM_TEXT("에피소드 선택")}, \
    {"M_OPTTTL", DOOM_TEXT("설정")}, \
    {"M_MSGON", DOOM_TEXT("켬")}, \
    {"M_MSGOFF", DOOM_TEXT("끔")},

#define KOREAN_TITLE_PROMPT DOOM_TEXT("메뉴를 열려면 P 버튼을 누르세요.")

// 화면 표시 및 게임 메시지
//

//
// D_Main.C
//
// 시작 메시지는 플랫폼의 바이트 문자열 출력 함수로 전달된다.
#define D_DEVSTR "Development mode ON.\n"
#define D_CDROM "CD-ROM Version: default.cfg from c:\\doomdata\n"

//
//        M_Menu.C
//
#define PRESSKEY DOOM_TEXT("계속하려면 A 버튼을 누르세요.")
#define PRESSYN DOOM_TEXT("A: 확인  B: 취소")
#define QUITMSG DOOM_TEXT("이 멋진 게임을\n정말 끝내시겠습니까?")
#define LOADNET DOOM_TEXT("네트워크 게임 중에는 불러올 수 없습니다.\n\n") PRESSKEY
#define QLOADNET DOOM_TEXT("네트워크 게임 중에는 빠른 불러오기를 할 수 없습니다.\n\n") PRESSKEY
#define QSAVESPOT DOOM_TEXT("빠른 저장 슬롯을 먼저 선택하세요.\n\n") PRESSKEY
#define SAVEDEAD DOOM_TEXT("플레이 중에만 저장할 수 있습니다.\n\n") PRESSKEY
#define QSPROMPT DOOM_TEXT("다음 저장을 덮어쓰시겠습니까?\n\n'%s'\n\n") PRESSYN
#define QLPROMPT DOOM_TEXT("다음 저장을 불러오시겠습니까?\n\n'%s'\n\n") PRESSYN

#define QSPROMPT_1 DOOM_TEXT("다음 저장을 덮어쓰시겠습니까?\n\n'")
#define QSPROMPT_2 DOOM_TEXT("'을 덮어쓰시겠습니까?\n\n") PRESSYN
#define QLPROMPT_1 DOOM_TEXT("다음 저장을 불러오시겠습니까?\n\n'%s")
#define QLPROMPT_2 DOOM_TEXT("'을 불러오시겠습니까?\n\n") PRESSYN

#define NEWGAME DOOM_TEXT("네트워크 게임 중에는\n새 게임을 시작할 수 없습니다.\n\n") PRESSKEY

#define NIGHTMARE DOOM_TEXT("정말 하시겠습니까?\n이 난이도는 자비가 없습니다.\n\n") PRESSYN

#define SWSTRING DOOM_TEXT("둠의 셰어웨어판입니다.\n\n나머지 에피소드는 정식판에서 플레이할 수 있습니다.\n\n") PRESSKEY

#define MSGOFF DOOM_TEXT("메시지 끔")
#define MSGON DOOM_TEXT("메시지 켬")
#define CROSSOFF DOOM_TEXT("조준점 끔")
#define CROSSON DOOM_TEXT("조준점 켬")
#define ALWAYSRUNOFF DOOM_TEXT("항상 달리기 끔")
#define ALWAYSRUNON DOOM_TEXT("항상 달리기 켬")
#define NETEND DOOM_TEXT("네트워크 게임은 끝낼 수 없습니다.\n\n") PRESSKEY
#define ENDGAME DOOM_TEXT("정말 게임을 끝내시겠습니까?\n\n") PRESSYN

#define DOSY DOOM_TEXT("A: 종료  B: 취소")

#define DETAILHI DOOM_TEXT("고화질")
#define DETAILLO DOOM_TEXT("저화질")
#define GAMMALVL0 DOOM_TEXT("감마 보정 끔")
#define GAMMALVL1 DOOM_TEXT("감마 보정 1단계")
#define GAMMALVL2 DOOM_TEXT("감마 보정 2단계")
#define GAMMALVL3 DOOM_TEXT("감마 보정 3단계")
#define GAMMALVL4 DOOM_TEXT("감마 보정 4단계")
#define EMPTYSTRING DOOM_TEXT("빈 슬롯")

//
// P_inter.C
//
#define GOTARMOR    DOOM_TEXT("방어구 획득.")
#define GOTMEGA     DOOM_TEXT("메가 아머 획득!")
#define GOTHTHBONUS DOOM_TEXT("체력 보너스 획득.")
#define GOTARMBONUS DOOM_TEXT("방어력 보너스 획득.")
#define GOTSTIM     DOOM_TEXT("소형 구급약 획득.")
#define GOTMEDINEED DOOM_TEXT("마침 꼭 필요했던 구급상자다!")
#define GOTMEDIKIT  DOOM_TEXT("구급상자 획득.")
#define GOTSUPER    DOOM_TEXT("초충전!")

#define GOTBLUECARD DOOM_TEXT("파란 카드 키 획득.")
#define GOTYELWCARD DOOM_TEXT("노란 카드 키 획득.")
#define GOTREDCARD  DOOM_TEXT("빨간 카드 키 획득.")
#define GOTBLUESKUL DOOM_TEXT("파란 해골 열쇠 획득.")
#define GOTYELWSKUL DOOM_TEXT("노란 해골 열쇠 획득.")
#define GOTREDSKULL DOOM_TEXT("빨간 해골 열쇠 획득.")

#define GOTINVUL    DOOM_TEXT("무적!")
#define GOTBERSERK  DOOM_TEXT("광폭화!")
#define GOTINVIS    DOOM_TEXT("반투명화")
#define GOTSUIT     DOOM_TEXT("방사선 차단복")
#define GOTMAP      DOOM_TEXT("전산 지도")
#define GOTVISOR    DOOM_TEXT("광증폭 고글")
#define GOTMSPHERE  DOOM_TEXT("메가스피어!")

#define GOTCLIP     DOOM_TEXT("탄창 획득.")
#define GOTCLIPBOX  DOOM_TEXT("총알 상자 획득.")
#define GOTROCKET   DOOM_TEXT("로켓 획득.")
#define GOTROCKBOX  DOOM_TEXT("로켓 상자 획득.")
#define GOTCELL     DOOM_TEXT("에너지 셀 획득.")
#define GOTCELLBOX  DOOM_TEXT("에너지 셀 묶음 획득.")
#define GOTSHELLS   DOOM_TEXT("산탄 4발 획득.")
#define GOTSHELLBOX DOOM_TEXT("산탄 상자 획득.")
#define GOTBACKPACK DOOM_TEXT("탄약이 가득한 배낭 획득!")

#define GOTBFG9000  DOOM_TEXT("BFG9000 획득! 바로 이거야.")
#define GOTCHAINGUN DOOM_TEXT("체인건 획득!")
#define GOTCHAINSAW DOOM_TEXT("전기톱이다! 썰어 줄 놈을 찾자!")
#define GOTLAUNCHER DOOM_TEXT("로켓 발사기 획득!")
#define GOTPLASMA   DOOM_TEXT("플라스마건 획득!")
#define GOTSHOTGUN  DOOM_TEXT("산탄총 획득!")
#define GOTSHOTGUN2 DOOM_TEXT("슈퍼 산탄총 획득!")

//
// P_Doors.C
//
#define PD_BLUEO    DOOM_TEXT("작동시키려면 파란 열쇠가 필요합니다.")
#define PD_REDO     DOOM_TEXT("작동시키려면 빨간 열쇠가 필요합니다.")
#define PD_YELLOWO  DOOM_TEXT("작동시키려면 노란 열쇠가 필요합니다.")
#define PD_BLUEK    DOOM_TEXT("이 문을 열려면 파란 열쇠가 필요합니다.")
#define PD_REDK     DOOM_TEXT("이 문을 열려면 빨간 열쇠가 필요합니다.")
#define PD_YELLOWK  DOOM_TEXT("이 문을 열려면 노란 열쇠가 필요합니다.")

//
// G_game.C
//
#define GGSAVED     DOOM_TEXT("게임을 저장했습니다.")

//
// HU_stuff.C
//
#define HUSTR_MSGU DOOM_TEXT("[메시지 미전송]")

#define HUSTR_E1M1 DOOM_TEXT("E1M1: 격납고")
#define HUSTR_E1M2 DOOM_TEXT("E1M2: 원자력 발전소")
#define HUSTR_E1M3 DOOM_TEXT("E1M3: 독소 정제소")
#define HUSTR_E1M4 DOOM_TEXT("E1M4: 지휘 통제실")
#define HUSTR_E1M5 DOOM_TEXT("E1M5: 포보스 연구소")
#define HUSTR_E1M6 DOOM_TEXT("E1M6: 중앙 처리 시설")
#define HUSTR_E1M7 DOOM_TEXT("E1M7: 컴퓨터 기지")
#define HUSTR_E1M8 DOOM_TEXT("E1M8: 포보스 변이 구역")
#define HUSTR_E1M9 DOOM_TEXT("E1M9: 군사 기지")

#define HUSTR_E2M1 DOOM_TEXT("E2M1: 데이모스 변이 구역")
#define HUSTR_E2M2 DOOM_TEXT("E2M2: 격리 구역")
#define HUSTR_E2M3 DOOM_TEXT("E2M3: 정제소")
#define HUSTR_E2M4 DOOM_TEXT("E2M4: 데이모스 연구소")
#define HUSTR_E2M5 DOOM_TEXT("E2M5: 지휘 본부")
#define HUSTR_E2M6 DOOM_TEXT("E2M6: 저주받은 자들의 회랑")
#define HUSTR_E2M7 DOOM_TEXT("E2M7: 부화 탱크")
#define HUSTR_E2M8 DOOM_TEXT("E2M8: 바벨탑")
#define HUSTR_E2M9 DOOM_TEXT("E2M9: 수수께끼의 요새")

#define HUSTR_E3M1 DOOM_TEXT("E3M1: 지옥의 성채")
#define HUSTR_E3M2 DOOM_TEXT("E3M2: 절망의 늪")
#define HUSTR_E3M3 DOOM_TEXT("E3M3: 복마전")
#define HUSTR_E3M4 DOOM_TEXT("E3M4: 고통의 집")
#define HUSTR_E3M5 DOOM_TEXT("E3M5: 불경한 대성당")
#define HUSTR_E3M6 DOOM_TEXT("E3M6: 에레보스산")
#define HUSTR_E3M7 DOOM_TEXT("E3M7: 림보")
#define HUSTR_E3M8 DOOM_TEXT("E3M8: 디스")
#define HUSTR_E3M9 DOOM_TEXT("E3M9: 굴길")

#define HUSTR_E4M1 DOOM_TEXT("E4M1: 발밑의 지옥")
#define HUSTR_E4M2 DOOM_TEXT("E4M2: 완전한 증오")
#define HUSTR_E4M3 DOOM_TEXT("E4M3: 악인을 베어라")
#define HUSTR_E4M4 DOOM_TEXT("E4M4: 날뛰는 악")
#define HUSTR_E4M5 DOOM_TEXT("E4M5: 그들은 회개하리라")
#define HUSTR_E4M6 DOOM_TEXT("E4M6: 악랄하게 너를 대적하리라")
#define HUSTR_E4M7 DOOM_TEXT("E4M7: 그리고 지옥이 뒤따랐다")
#define HUSTR_E4M8 DOOM_TEXT("E4M8: 잔혹한 자들에게")
#define HUSTR_E4M9 DOOM_TEXT("E4M9: 공포")

#define HUSTR_1 DOOM_TEXT("레벨 1: 입구")
#define HUSTR_2 DOOM_TEXT("레벨 2: 지하 회랑")
#define HUSTR_3 DOOM_TEXT("레벨 3: 시련의 길")
#define HUSTR_4 DOOM_TEXT("레벨 4: 초점")
#define HUSTR_5 DOOM_TEXT("레벨 5: 폐기물 터널")
#define HUSTR_6 DOOM_TEXT("레벨 6: 압착기")
#define HUSTR_7 DOOM_TEXT("레벨 7: 죽도록 간단해")
#define HUSTR_8 DOOM_TEXT("레벨 8: 속임수와 함정")
#define HUSTR_9 DOOM_TEXT("레벨 9: 구덩이")
#define HUSTR_10 DOOM_TEXT("레벨 10: 급유 기지")
#define HUSTR_11 DOOM_TEXT("레벨 11: 파괴의 원!")

#define HUSTR_12 DOOM_TEXT("레벨 12: 공장")
#define HUSTR_13 DOOM_TEXT("레벨 13: 도심")
#define HUSTR_14 DOOM_TEXT("레벨 14: 깊숙한 소굴")
#define HUSTR_15 DOOM_TEXT("레벨 15: 공업 지대")
#define HUSTR_16 DOOM_TEXT("레벨 16: 교외")
#define HUSTR_17 DOOM_TEXT("레벨 17: 공동주택")
#define HUSTR_18 DOOM_TEXT("레벨 18: 안뜰")
#define HUSTR_19 DOOM_TEXT("레벨 19: 성채")
#define HUSTR_20 DOOM_TEXT("레벨 20: 잡았다!")

#define HUSTR_21 DOOM_TEXT("레벨 21: 열반")
#define HUSTR_22 DOOM_TEXT("레벨 22: 지하 묘지")
#define HUSTR_23 DOOM_TEXT("레벨 23: 신나는 드럼통")
#define HUSTR_24 DOOM_TEXT("레벨 24: 협곡")
#define HUSTR_25 DOOM_TEXT("레벨 25: 피의 폭포")
#define HUSTR_26 DOOM_TEXT("레벨 26: 버려진 광산")
#define HUSTR_27 DOOM_TEXT("레벨 27: 괴물 아파트")
#define HUSTR_28 DOOM_TEXT("레벨 28: 영혼의 세계")
#define HUSTR_29 DOOM_TEXT("레벨 29: 살아 있는 종말")
#define HUSTR_30 DOOM_TEXT("레벨 30: 죄악의 우상")

#define HUSTR_31 DOOM_TEXT("레벨 31: 울펜슈타인")
#define HUSTR_32 DOOM_TEXT("레벨 32: 그로세")

#define PHUSTR_1 DOOM_TEXT("레벨 1: 콩고")
#define PHUSTR_2 DOOM_TEXT("레벨 2: 영혼의 우물")
#define PHUSTR_3 DOOM_TEXT("레벨 3: 아즈텍")
#define PHUSTR_4 DOOM_TEXT("레벨 4: 우리 속")
#define PHUSTR_5 DOOM_TEXT("레벨 5: 유령 마을")
#define PHUSTR_6 DOOM_TEXT("레벨 6: 남작의 소굴")
#define PHUSTR_7 DOOM_TEXT("레벨 7: 덫에 걸린 뜰")
#define PHUSTR_8 DOOM_TEXT("레벨 8: 영역")
#define PHUSTR_9 DOOM_TEXT("레벨 9: 도살장")
#define PHUSTR_10 DOOM_TEXT("레벨 10: 맹공")
#define PHUSTR_11 DOOM_TEXT("레벨 11: 사냥감")

#define PHUSTR_12 DOOM_TEXT("레벨 12: 속도")
#define PHUSTR_13 DOOM_TEXT("레벨 13: 지하 납골당")
#define PHUSTR_14 DOOM_TEXT("레벨 14: 창세기")
#define PHUSTR_15 DOOM_TEXT("레벨 15: 황혼")
#define PHUSTR_16 DOOM_TEXT("레벨 16: 징조")
#define PHUSTR_17 DOOM_TEXT("레벨 17: 시설 단지")
#define PHUSTR_18 DOOM_TEXT("레벨 18: 뉴로스피어")
#define PHUSTR_19 DOOM_TEXT("레벨 19: 적")
#define PHUSTR_20 DOOM_TEXT("레벨 20: 죽음의 영역")

#define PHUSTR_21 DOOM_TEXT("레벨 21: 학살자")
#define PHUSTR_22 DOOM_TEXT("레벨 22: 불가능한 임무")
#define PHUSTR_23 DOOM_TEXT("레벨 23: 묘비")
#define PHUSTR_24 DOOM_TEXT("레벨 24: 최후의 개척지")
#define PHUSTR_25 DOOM_TEXT("레벨 25: 어둠의 사원")
#define PHUSTR_26 DOOM_TEXT("레벨 26: 벙커")
#define PHUSTR_27 DOOM_TEXT("레벨 27: 적그리스도")
#define PHUSTR_28 DOOM_TEXT("레벨 28: 하수도")
#define PHUSTR_29 DOOM_TEXT("레벨 29: 소음의 오디세이")
#define PHUSTR_30 DOOM_TEXT("레벨 30: 지옥의 관문")

#define PHUSTR_31 DOOM_TEXT("레벨 31: 사이버 소굴")
#define PHUSTR_32 DOOM_TEXT("레벨 32: 덤벼 봐")

#define THUSTR_1 DOOM_TEXT("레벨 1: 시스템 제어실")
#define THUSTR_2 DOOM_TEXT("레벨 2: 인간 바비큐")
#define THUSTR_3 DOOM_TEXT("레벨 3: 전력 제어실")
#define THUSTR_4 DOOM_TEXT("레벨 4: 웜홀")
#define THUSTR_5 DOOM_TEXT("레벨 5: 격납고")
#define THUSTR_6 DOOM_TEXT("레벨 6: 사냥철")
#define THUSTR_7 DOOM_TEXT("레벨 7: 감옥")
#define THUSTR_8 DOOM_TEXT("레벨 8: 금속")
#define THUSTR_9 DOOM_TEXT("레벨 9: 요새")
#define THUSTR_10 DOOM_TEXT("레벨 10: 구원")
#define THUSTR_11 DOOM_TEXT("레벨 11: 저장 시설")

#define THUSTR_12 DOOM_TEXT("레벨 12: 분화구")
#define THUSTR_13 DOOM_TEXT("레벨 13: 독성 폐기물 처리장")
#define THUSTR_14 DOOM_TEXT("레벨 14: 제철소")
#define THUSTR_15 DOOM_TEXT("레벨 15: 사각지대")
#define THUSTR_16 DOOM_TEXT("레벨 16: 가장 깊은 곳")
#define THUSTR_17 DOOM_TEXT("레벨 17: 처리 구역")
#define THUSTR_18 DOOM_TEXT("레벨 18: 분쇄 공장")
#define THUSTR_19 DOOM_TEXT("레벨 19: 출하 및 재생성")
#define THUSTR_20 DOOM_TEXT("레벨 20: 중앙 처리 시설")

#define THUSTR_21 DOOM_TEXT("레벨 21: 관리 본부")
#define THUSTR_22 DOOM_TEXT("레벨 22: 거주 구역")
#define THUSTR_23 DOOM_TEXT("레벨 23: 달 채굴 계획")
#define THUSTR_24 DOOM_TEXT("레벨 24: 채석장")
#define THUSTR_25 DOOM_TEXT("레벨 25: 남작의 소굴")
#define THUSTR_26 DOOM_TEXT("레벨 26: 발리스틱스")
#define THUSTR_27 DOOM_TEXT("레벨 27: 고통의 산")
#define THUSTR_28 DOOM_TEXT("레벨 28: 작은 지옥")
#define THUSTR_29 DOOM_TEXT("레벨 29: 스틱스강")
#define THUSTR_30 DOOM_TEXT("레벨 30: 마지막 호출")

#define THUSTR_31 DOOM_TEXT("레벨 31: 파라오")
#define THUSTR_32 DOOM_TEXT("레벨 32: 카리브해")

// 채팅 매크로는 기존 1바이트 문자 전송 형식을 사용한다.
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

#define HUSTR_TALKTOSELF1 DOOM_TEXT("혼잣말을 중얼거린다.")
#define HUSTR_TALKTOSELF2 DOOM_TEXT("거기 누구야?")
#define HUSTR_TALKTOSELF3 DOOM_TEXT("제 말에 제가 놀란다.")
#define HUSTR_TALKTOSELF4 DOOM_TEXT("횡설수설하기 시작한다.")
#define HUSTR_TALKTOSELF5 DOOM_TEXT("정신줄을 놓았다...")

#define HUSTR_MESSAGESENT DOOM_TEXT("[메시지 전송 완료]")

// 채팅 대상 선택 키는 네트워크 채팅에 사용한다.

#define HUSTR_PLRGREEN  DOOM_TEXT("초록: ")
#define HUSTR_PLRINDIGO DOOM_TEXT("남색: ")
#define HUSTR_PLRBROWN  DOOM_TEXT("갈색: ")
#define HUSTR_PLRRED    DOOM_TEXT("빨강: ")

#define HUSTR_KEYGREEN  'g'
#define HUSTR_KEYINDIGO 'i'
#define HUSTR_KEYBROWN  'b'
#define HUSTR_KEYRED    'r'

//
// AM_map.C
//

#define AMSTR_FOLLOWON  DOOM_TEXT("따라가기 켬")
#define AMSTR_FOLLOWOFF DOOM_TEXT("따라가기 끔")

#define AMSTR_GRIDON    DOOM_TEXT("격자 켬")
#define AMSTR_GRIDOFF   DOOM_TEXT("격자 끔")

#define AMSTR_MARKEDSPOT    DOOM_TEXT("표시 지점")
#define AMSTR_MARKSCLEARED  DOOM_TEXT("모든 표시를 지웠습니다.")

//
// ST_stuff.C
//

#define STSTR_MUS       DOOM_TEXT("음악 변경")
#define STSTR_NOMUS     DOOM_TEXT("선택할 수 없습니다.")
#define STSTR_DQDON     DOOM_TEXT("무적 모드 켬")
#define STSTR_DQDOFF    DOOM_TEXT("무적 모드 끔")

#define STSTR_KFAADDED  DOOM_TEXT("무기, 탄약, 열쇠 획득")
#define STSTR_FAADDED   DOOM_TEXT("무기, 탄약 획득")

#define STSTR_NCON      DOOM_TEXT("벽 통과 켬")
#define STSTR_NCOFF     DOOM_TEXT("벽 통과 끔")

#define STSTR_BEHOLD    DOOM_TEXT("무적, 광폭화, 은신, 차단복, 지도, 광증폭")
#define STSTR_BEHOLDX   DOOM_TEXT("강화 효과 전환")

#define STSTR_CHOPPERS  DOOM_TEXT("... 이거 쓸 만한데. - GM")
#define STSTR_CLEV      DOOM_TEXT("레벨 이동 중...")

//
// F_Finale.C
//
#define E1TEXT \
DOOM_TEXT("그 무서운 놈들을 쓰러뜨리고\n") \
DOOM_TEXT("달 기지를 싹 쓸었으면 이겨야 하는 거 아냐?\n") \
DOOM_TEXT("그렇잖아? 두둑한 보상과 귀환표는 어디 갔지?\n") \
DOOM_TEXT("젠장, 이게 뭐야? 이렇게 끝날 리가 없는데!\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("썩은 고기 냄새가 진동한다.\n") \
DOOM_TEXT("여긴 사라진 데이모스 기지 같은데.\n") \
DOOM_TEXT("아무래도 지옥의 해안에 갇힌 모양이다.\n") \
DOOM_TEXT("살아서 나가려면 뚫고 가는 수밖에.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("둠의 모험을 계속하려면 지옥의 해안과\n") \
DOOM_TEXT("그 뒤를 잇는 불지옥을 플레이하라!\n")


#define E2TEXT \
DOOM_TEXT("해냈다! 사라진 데이모스 기지를 지배하던\n") \
DOOM_TEXT("끔찍한 사이버데몬을 쓰러뜨렸다. 승리다!\n") \
DOOM_TEXT("그런데… 여긴 어디지? 달의 가장자리까지\n") \
DOOM_TEXT("기어가 아래를 내려다본 순간, 끔찍한 진실이\n") \
DOOM_TEXT("눈앞에 펼쳐진다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("데이모스가 지옥 바로 위에 떠 있다!\n") \
DOOM_TEXT("지옥에서 탈출한 사람 얘기는 들은 적 없다.\n") \
DOOM_TEXT("하지만 저놈들은 네 이름을 들은 걸\n") \
DOOM_TEXT("후회하게 될 거다!\n") \
DOOM_TEXT("서둘러 밧줄을 타고 지옥 땅으로 내려간다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("이제 둠의 마지막 장, 불지옥으로!")


#define E3TEXT \
DOOM_TEXT("달 기지 침공을 꾸며 수많은 목숨을 앗아간\n") \
DOOM_TEXT("역겨운 스파이더데몬을 영영 박살 냈다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("숨겨진 문이 열리고, 너는 그 안으로 들어간다.\n") \
DOOM_TEXT("지옥도 너를 더는 붙잡아 둘 수 없다.\n") \
DOOM_TEXT("이번만큼은 지옥도 공평하다.\n") \
DOOM_TEXT("문을 나서자 지구의 푸른 들판이 펼쳐진다!\n") \
DOOM_TEXT("드디어 고향이다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("네가 날뛰는 악과 싸우는 사이,\n") \
DOOM_TEXT("지구에는 무슨 일이 있었을까?\n") \
DOOM_TEXT("지옥의 괴물들이 너를 따라 그 문을\n") \
DOOM_TEXT("넘어오지는 못했으니 다행이다…")


#define E4TEXT \
DOOM_TEXT("스파이더 마스터마인드는 마지막 결전을 앞두고\n") \
DOOM_TEXT("지옥의 군단을 먼저 내보낸 모양이다.\n") \
DOOM_TEXT("너는 그 끔찍한 괴물 앞에서도 물러서지 않고\n") \
DOOM_TEXT("진정한 영웅답게 악마 떼에 영원한 저주와\n") \
DOOM_TEXT("고통을 안겼다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("어차피 네 애완 토끼 데이지에게\n") \
DOOM_TEXT("그런 짓을 한 대가는 누군가 치러야 했다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("하지만 이제 눈앞에는 더 큰 고통과\n") \
DOOM_TEXT("피바람이 기다린다. 악마 떼가\n") \
DOOM_TEXT("우리 도시 곳곳에서 날뛰고 있다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("다음 목적지는 지구 위의 지옥!")


// 6번 레벨을 마친 뒤 표시한다.
#define C1TEXT \
DOOM_TEXT("괴물에게 점령된 우주항 깊숙이 들어왔다.\n") \
DOOM_TEXT("그런데 뭔가 이상하다. 괴물들이 자신들의\n") \
DOOM_TEXT("세계를 끌고 와 우주항의 기술을\n") \
DOOM_TEXT("뒤틀어 놓고 있다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("앞에는 요새로 둘러싸인 지옥의 전초기지가 있다.\n") \
DOOM_TEXT("저곳을 뚫으면 우주 기지의 음산한 심장부에서\n") \
DOOM_TEXT("지구인들의 탈출을 막는 스위치를 찾을 수 있다.")

// 11번 레벨을 마친 뒤 표시한다.
#define C2TEXT \
DOOM_TEXT("이겼다! 네 덕분에 인류는 지구를 탈출해\n") \
DOOM_TEXT("악몽에서 벗어났다. 이제 지구에 남은 인간은\n") \
DOOM_TEXT("너 하나뿐이다. 식인 돌연변이와 육식 외계인,\n") \
DOOM_TEXT("악령들이 유일한 이웃이다.\n") \
DOOM_TEXT("인류를 구했다는 데 만족하며 죽음을 기다린다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("그때 지구 관제소에서 우주를 통해 연락이 온다.\n") \
DOOM_TEXT("\"센서가 침공의 근원지를 찾았다. 그곳으로\n") \
DOOM_TEXT("가면 놈들이 들어오는 길을 막을 수 있을 거다.\n") \
DOOM_TEXT("외계 기지는 네가 살던 도시 한복판,\n") \
DOOM_TEXT("우주항에서 멀지 않은 곳에 있다.\"\n") \
DOOM_TEXT("너는 고통을 참으며 천천히 몸을 일으켜\n") \
DOOM_TEXT("다시 싸움 속으로 뛰어든다.")


// 20번 레벨을 마친 뒤 표시한다.
#define C3TEXT \
DOOM_TEXT("타락한 도시 한복판. 사방이 적의 시체다.\n") \
DOOM_TEXT("이쪽에서는 괴물들이 들어오는 관문을\n") \
DOOM_TEXT("부술 방법이 보이지 않는다.\n") \
DOOM_TEXT("이를 악물고 관문 안으로 몸을 던진다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("저편에는 관문을 닫을 방법이 있을 것이다.\n") \
DOOM_TEXT("거기까지 가려면 지옥을 지나야 한다고?\n") \
DOOM_TEXT("이제 와서 그게 무슨 상관인가?")


// 29번 레벨을 마친 뒤 표시한다.
#define C4TEXT \
DOOM_TEXT("드러난 뇌에 로켓을 퍼붓자, 지금껏 본 적 없는\n") \
DOOM_TEXT("거대한 악마의 흉측한 얼굴이 무너져 내린다.\n") \
DOOM_TEXT("괴물은 쪼그라들며 죽어 가고,\n") \
DOOM_TEXT("마구 휘두르는 팔다리가 지옥의 지표를\n") \
DOOM_TEXT("끝도 없이 쓸어 버린다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("해냈다. 침공은 끝났다. 지구는 살아남았고,\n") \
DOOM_TEXT("지옥은 쑥대밭이다. 이제 악인들은 죽으면\n") \
DOOM_TEXT("어디로 가려나? 이마의 땀을 훔치고\n") \
DOOM_TEXT("고향으로 향하는 긴 여정을 시작한다.\n") \
DOOM_TEXT("지구를 다시 세우는 일이 지구를 망가뜨리는\n") \
DOOM_TEXT("것보다는 훨씬 재미있을 것이다.\n")



// 31번 레벨에 들어가기 전에 표시한다.
#define C5TEXT \
DOOM_TEXT("축하한다! 비밀 레벨을 찾았다!\n") \
DOOM_TEXT("악마가 아니라 인간이 지은 곳 같다.\n") \
DOOM_TEXT("이 지옥 구석에는 어떤 놈들이 갇혀 있을까?")


// 32번 레벨에 들어가기 전에 표시한다.
#define C6TEXT \
DOOM_TEXT("축하한다! 특급 비밀 레벨을 찾았다!\n") \
DOOM_TEXT("여긴 화끈하게 돌파하는 편이 좋을 거다!\n")


// 6번 레벨을 마친 뒤 표시한다.
#define P1TEXT \
DOOM_TEXT("수호자의 시체에서 김이 피어오른다.\n") \
DOOM_TEXT("수호자를 쓰러뜨려 지옥의 더러운 손아귀에서\n") \
DOOM_TEXT("가속기를 빼앗았다. 한숨 돌리며 방을 둘러본다.\n") \
DOOM_TEXT("젠장! 작동하는 시제품이 적어도 하나는\n") \
DOOM_TEXT("있어야 하는데 보이지 않는다.\n") \
DOOM_TEXT("악마들이 가져간 게 틀림없다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("시제품을 찾지 못하면 지금껏 한 일이\n") \
DOOM_TEXT("모두 헛수고다. 계속 움직이고, 싸우고,\n") \
DOOM_TEXT("죽여라. 아, 끝까지 살아남는 것도 잊지 말고.")


// 11번 레벨을 마친 뒤 표시한다.
#define P2TEXT \
DOOM_TEXT("치명적인 아크바일의 미궁도 너를 막지 못했다.\n") \
DOOM_TEXT("가속기 시제품에 도착한 너는 순식간에\n") \
DOOM_TEXT("그것을 영구히 작동 불능으로 만든다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("이런 일이라면 네 전문이지.")


// 20번 레벨을 마친 뒤 표시한다.
#define P3TEXT \
DOOM_TEXT("악마 소굴의 심장부까지 두들겨 부수며 들어왔다.\n") \
DOOM_TEXT("이제 지구로 흉측한 새끼들을 쏟아 보내는\n") \
DOOM_TEXT("문지기를 찾아 없앨 차례다.\n") \
DOOM_TEXT("못된 놈이긴 하지. 하지만 누가 더한지\n") \
DOOM_TEXT("너는 잘 알고 있다!\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("사납게 웃으며 장비를 점검하고,\n") \
DOOM_TEXT("저놈에게 네가 만든 지옥을 맛보일 준비를 한다!")

// 30번 레벨을 마친 뒤 표시한다.
#define P4TEXT \
DOOM_TEXT("문지기의 사악한 얼굴이 사방으로 튀었다.\n") \
DOOM_TEXT("갈가리 찢긴 시체가 쓰러지자 거꾸로 열린\n") \
DOOM_TEXT("관문이 마지막 가속기 시제품의 잔해와\n") \
DOOM_TEXT("남은 몇 마리 악마를 빨아들인다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("끝났다. 지옥은 착한 산 사람 대신\n") \
DOOM_TEXT("나쁜 망자들을 괴롭히던 일로 돌아갔다.\n") \
DOOM_TEXT("손주들에게 네 관에 로켓 발사기를 넣어 달라고\n") \
DOOM_TEXT("해 둬라. 네가 죽어 지옥에 간다면,\n") \
DOOM_TEXT("마지막으로 청소할 때 필요할 테니…")

// 31번 레벨에 들어가기 전에 표시한다.
#define P5TEXT \
DOOM_TEXT("두 번째로 어려운 레벨을 찾았다.\n") \
DOOM_TEXT("한두 레벨 전에 저장해 뒀길 바란다.\n") \
DOOM_TEXT("저장 안 했다면 실컷 죽을 각오나 해라.\n") \
DOOM_TEXT("베테랑 해병만 도전하길.")

// 32번 레벨에 들어가기 전에 표시한다.
#define P6TEXT \
DOOM_TEXT("가장 어려운 레벨은 대체 뭘까 궁금했지?\n") \
DOOM_TEXT("이제 알겠지. 아무도 살아서 못 나간다.")


#define T1TEXT \
DOOM_TEXT("괴물로 들끓는 실험실을 싸워서 빠져나왔다.\n") \
DOOM_TEXT("UAC가 이번에도 된통 당한 모양이다.\n") \
DOOM_TEXT("직원이 이렇게 자주 갈려 나가니,\n") \
DOOM_TEXT("요즘은 단체보험에 들기도 힘들겠군.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("앞에는 군사 시설이 있다. 병든 괴물들이\n") \
DOOM_TEXT("너를 물어뜯고 싶어 안달이 났다.\n") \
DOOM_TEXT("운이 좋으면 시설 어딘가에 쓸 만한\n") \
DOOM_TEXT("군용 무기가 남아 있을 것이다.")


#define T2TEXT \
DOOM_TEXT("앞쪽에서 중장비가 돌아가는 소리가 들린다.\n") \
DOOM_TEXT("새 악마를 찍어 내는 소리가 아니길 바란다.\n") \
DOOM_TEXT("하지만 필요하다면 한 떼를 통째로 쓸어 버릴\n") \
DOOM_TEXT("준비는 돼 있다. 놈들은 피의 잔치를 벌일\n") \
DOOM_TEXT("작정인지도 모르지만, 지금 너는 미치광이\n") \
DOOM_TEXT("2천 명을 한 몸에 몰아넣은 살인마처럼 사납다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("쉽게 쓰러져 줄 생각은 없다.")


#define T3TEXT \
DOOM_TEXT("눈앞에 펼쳐진 광경이 젠장, 아주 익숙하다.\n") \
DOOM_TEXT("똥을 튀긴 듯한 냄새도 익숙하다.\n") \
DOOM_TEXT("전에도 이곳이 싫었고 지금도 딱히\n") \
DOOM_TEXT("좋아할 생각은 없다. 곱씹을수록 화가 치민다.\n") \
DOOM_TEXT("총을 들어 올리자 험악한 미소가 번진다.\n") \
DOOM_TEXT("이제 누가 당할 차례인지 정해 볼까.")

#define T4TEXT \
DOOM_TEXT("갑자기 온 세상이 조용해진다.\n") \
DOOM_TEXT("지옥의 고통스러운 메아리가 잦아들고\n") \
DOOM_TEXT("악몽 같던 하늘이 푸르게 변한다.\n") \
DOOM_TEXT("괴물의 시체 더미가 공기를 채웠던\n") \
DOOM_TEXT("지독한 악취와 함께 사라지기 시작한다.\n") \
DOOM_TEXT("맙소사, 해낸 건가. 정말로 이긴 걸까?\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("멀리서 뭔가 우르릉거린다.\n") \
DOOM_TEXT("악마를 토해 내던 놈의 부서진 해골 안에서\n") \
DOOM_TEXT("푸른 빛이 피어오른다.")


#define T5TEXT \
DOOM_TEXT("이번엔 뭐지? 전혀 다른 곳이다.\n") \
DOOM_TEXT("투탕카멘의 집 같기도 하군. 뭐, 여기 뭐가\n") \
DOOM_TEXT("있든 평소보다 더 끔찍하진 않겠지. 설마?\n") \
DOOM_TEXT("잠든 신은 그냥 내버려 두는 게 좋을지도…")


#define T6TEXT \
DOOM_TEXT("휴가를 떠날 시간이다. 지옥의 배때지를\n") \
DOOM_TEXT("터뜨렸으니 이제 좀 쉬어도 되겠지.\n") \
DOOM_TEXT("다음번엔 다른 누가 지옥을 박살 내 줬으면\n") \
DOOM_TEXT("좋겠군, 하고 혼잣말한다.\n") \
DOOM_TEXT("앞에는 맑은 물이 흐르고 옛 건물이 늘어선\n") \
DOOM_TEXT("조용한 마을이 있다. 아무래도 악마는 없어 보인다.\n") \
DOOM_TEXT("\n") \
DOOM_TEXT("수송선에서 내리는 순간,\n") \
DOOM_TEXT("사이버데몬의 쇠신발 소리가 쿵 하고 울린다.")


//
// 엔딩 등장인물 이름
//
#define CC_ZOMBIE   DOOM_TEXT("좀비 병사")
#define CC_SHOTGUN  DOOM_TEXT("산탄총 병사")
#define CC_HEAVY    DOOM_TEXT("중화기병")
#define CC_IMP      DOOM_TEXT("임프")
#define CC_DEMON    DOOM_TEXT("데몬")
#define CC_LOST     DOOM_TEXT("길 잃은 영혼")
#define CC_CACO     DOOM_TEXT("카코데몬")
#define CC_HELL     DOOM_TEXT("헬 나이트")
#define CC_BARON    DOOM_TEXT("지옥의 남작")
#define CC_ARACH    DOOM_TEXT("아라크노트론")
#define CC_PAIN     DOOM_TEXT("페인 엘리멘탈")
#define CC_REVEN    DOOM_TEXT("레버넌트")
#define CC_MANCU    DOOM_TEXT("맨큐버스")
#define CC_ARCH     DOOM_TEXT("아크바일")
#define CC_SPIDER   DOOM_TEXT("스파이더 마스터마인드")
#define CC_CYBER    DOOM_TEXT("사이버데몬")
#define CC_HERO     DOOM_TEXT("우리의 영웅")

/* 원격 플레이어가 접속을 종료했을 때 표시하는 HUD 알림입니다. 플레이어 번호를 갱신하는 코드가 0부터 센 인덱스 7을 사용한다. */
#define NETMSG_PLAYER_LEFT DOOM_TEXT("접속 참가자 1 퇴장")

/* 플레이어의 전진 이동량이 터보 기준을 넘으면 HUD의 플레이어 이름 뒤에 붙는 문구입니다. */
#define HUSTR_PLAYER_TURBO_SUFFIX DOOM_TEXT(" 터보 발동!")

/* 네트워크 저장 기본 이름은 저장 파일의 ASCII 이름 필드에 기록된다. */
#define NET_SAVE_DESCRIPTION "NET GAME"

/* 기본 레벨 이름 목록의 추가 에피소드 슬롯에 쓰는 자동 지도 임시 제목입니다. */
#define HUSTR_NEWLEVEL DOOM_TEXT("새 레벨")

/* 스크린샷 루틴이 PCX 파일을 기록한 뒤 표시하는 HUD 알림입니다. */
#define HUSTR_SCREENSHOT_TAKEN DOOM_TEXT("화면을 캡처했습니다.")

/* 플레이어가 비밀 구역에 처음 들어갔을 때 표시하는 HUD 알림입니다. */
#define HUSTR_SECRET_FOUND DOOM_TEXT("비밀 구역을 발견했습니다!")

/* 남아서 악마를 더 물리치자고 권하는 종료 확인 문구입니다. */
#define QUITMSG_MORE_DEMONS DOOM_TEXT("가지 마. 아직 구워 줄 악마가\n잔뜩 남았잖아!")

/* 전투가 피바다가 되니 물러나자고 제안하는 종료 확인 문구입니다. */
#define QUITMSG_BLOODBATH DOOM_TEXT("여기서 빠져나가자.\n곧 피바다가 되겠어!")

/* 게임을 계속하는 것보다 DOS로 돌아가는 게 더 나쁘다고 농담하는 종료 확인 문구입니다. */
#define QUITMSG_DOS_WORSE DOOM_TEXT("나라면 안 나가겠어.\nDOS 쪽이 훨씬 끔찍하거든.")

/* 플레이어가 게임보다 DOS를 더 좋아한다고 놀리는 종료 확인 문구입니다. */
#define QUITMSG_DOS_PREFERENCE DOOM_TEXT("나보다 DOS가 더 좋다는\n말이지?")

/* 모퉁이 너머에 악마가 기다린다고 경고하는 종료 확인 문구입니다. */
#define QUITMSG_DEMON_AROUND_CORNER DOOM_TEXT("아직 가지 마. 저 모퉁이 뒤에\n악마가 기다리고 있어!")

/* 다음에 돌아오면 가만두지 않겠다고 도발하는 종료 확인 문구입니다. */
#define QUITMSG_TOAST_ON_RETURN DOOM_TEXT("다음에 또 들어오기만 해 봐.\n노릇하게 구워 주지.")

/* 떠나도 신경 쓰지 않는 척하며 플레이어를 도발하는 종료 확인 문구입니다. */
#define QUITMSG_FEIGNED_INDIFFERENCE DOOM_TEXT("갈 테면 가. 내가 눈이나 깜빡할 줄 알아?")

/* 떠나면 8분의 1을 잃는다고 말하는 종료 확인 문구입니다. */
#define QUITMSG_LOST_EIGHTH DOOM_TEXT("끝내겠다고?\n그럼 그대는 8분의 1을 잃었노라!")

/* DOS 프롬프트에 차원 샴블러가 기다린다고 경고하는 종료 확인 문구입니다. */
#define QUITMSG_SHAMBLER_AT_PROMPT DOOM_TEXT("아직 가지 마. DOS 프롬프트에서\n차원 샴블러가 기다리고 있어!")

/* 플레이어가 돌아갈 프로그램이 지루하다고 비꼬는 종료 확인 문구입니다. */
#define QUITMSG_BORING_PROGRAMS DOOM_TEXT("썩 나가서 그 지루한\n프로그램이나 돌려.")

/* 플레이어의 상사가 데스매치에 도전한다는 가정으로 도발하는 종료 확인 문구입니다. */
#define QUITMSG_BOSS_DEATHMATCH DOOM_TEXT("내가 네 상사였으면\n당장 데스매치로 붙었어!")

/* 떠나면 처치 기록을 잃는다고 경고하는 종료 확인 문구입니다. */
#define QUITMSG_FORFEIT_BODY_COUNT DOOM_TEXT("이봐, 지금 떠나면\n처치 기록은 전부 날아간다고!")

/* 다시 돌아오면 방망이를 들고 기다리겠다고 위협하는 종료 확인 문구입니다. */
#define QUITMSG_BAT_ON_RETURN DOOM_TEXT("갈 테면 가. 돌아올 땐\n방망이 들고 기다릴 테니.")

/* 종료를 생각한 플레이어를 때리겠다고 위협하는 종료 확인 문구입니다. */
#define QUITMSG_SMACK_FOR_QUITTING DOOM_TEXT("나갈 생각을 하다니.\n한 대 안 맞은 걸 다행으로 알아.")

/* 플레이어를 모욕하며 나가라고 하는 종료 확인 문구입니다. */
#define QUITMSG_VULGAR_DISMISSAL DOOM_TEXT("엿 먹어, 겁쟁이야!\n당장 꺼져!")

/* 떠나는 플레이어에게 노골적인 성적 위협을 하는 종료 확인 문구입니다. */
#define QUITMSG_VULGAR_THREAT DOOM_TEXT("나가면 네 종기 구멍에\n싸질러 버릴 거야!")

/* 떠나는 플레이어에게 종교적 소재를 섞은 노골적인 성적 조롱을 하는 종료 확인 문구입니다. */
#define QUITMSG_BLASPHEMOUS_TAUNT DOOM_TEXT("네가 나가면 주님한테\n내 정액을 마시게 할 거야.")

/* 게임에서 욕설을 써도 되는지 묻는 방백 형식의 종료 확인 문구입니다. */
#define QUITMSG_PROFANITY_ASIDE DOOM_TEXT("론, 게임에서 '씨발'이라고\n해도 되는 거야?")

/* 괴물과 레벨이 더 있을 뿐이라며 게임을 깎아내리는 종료 확인 문구입니다. */
#define QUITMSG_MORE_MONSTERS_AND_LEVELS DOOM_TEXT("나라면 나가겠어. 괴물 더 잡고\n레벨 더 도는 게 다잖아. 웃기네.")

/* 떠나는 플레이어를 겁쟁이라고 욕하는 종료 확인 문구입니다. */
#define QUITMSG_VULGAR_CHALLENGE DOOM_TEXT("엿이나 먹어, 멍청아!\n너 완전 쫄보잖아!")

#endif

//-----------------------------------------------------------------------------
//
// $Log:$
//
//-----------------------------------------------------------------------------
