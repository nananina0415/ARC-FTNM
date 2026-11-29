#ifndef L_CONTROLS_H
#define L_CONTROLS_H

#define DOOM_PC_CONTROL_BINDINGS

#if defined(DOOM_LANGUAGE_KOREAN)
#define PRESSKEY DOOM_TEXT("아무 키나 누르세요.")
#define PRESSYN DOOM_TEXT("Y: 확인  N: 취소")
#define DOSY DOOM_TEXT("Y: 종료  N: 취소")
#define DOOM_TITLE_PROMPT DOOM_TEXT("메뉴를 열려면 Esc를 누르세요.")
#define DOOM_RETURN_TO_TITLE DOOM_TEXT("타이틀로 돌아가기")
#define DOOM_CONTROLS_TITLE DOOM_TEXT("조작법")
#define DOOM_CONTROL_MOVE DOOM_TEXT("전진 / 후진")
#define DOOM_CONTROL_TURN DOOM_TEXT("좌회전 / 우회전")
#define DOOM_CONTROL_STRAFE DOOM_TEXT("좌우 이동")
#define DOOM_CONTROL_FIRE DOOM_TEXT("발사")
#define DOOM_CONTROL_USE DOOM_TEXT("문 열기 / 스위치 사용")
#define DOOM_CONTROL_RUN DOOM_TEXT("달리기")
#define DOOM_CONTROL_WEAPON DOOM_TEXT("이전 / 다음 무기")
#define DOOM_CONTROLS_ROWS \
    {DOOM_TEXT("마우스: 조준 및 발사"), 0}, \
    {DOOM_TEXT("1~7: 무기 선택  Tab: 지도"), 0}, \
    {DOOM_TEXT("Esc: 메뉴 열기 / 닫기"), 0}, \
    {DOOM_TEXT("Enter: 선택  Backspace: 뒤로"), 0}, \
    {DOOM_TEXT("Y: 확인  N: 취소"), 0}
#elif defined(FRENCH)
#define PRESSKEY DOOM_TEXT("APPUYEZ SUR UNE TOUCHE.")
#define PRESSYN DOOM_TEXT("Y : OUI  N : NON")
#define DOSY DOOM_TEXT("Y : QUITTER  N : ANNULER")
#define DOOM_RETURN_TO_TITLE DOOM_TEXT("RETOUR AU TITRE")
#define DOOM_CONTROLS_TITLE DOOM_TEXT("COMMANDES")
#define DOOM_CONTROL_MOVE DOOM_TEXT("AVANCER / RECULER")
#define DOOM_CONTROL_TURN DOOM_TEXT("TOURNER")
#define DOOM_CONTROL_STRAFE DOOM_TEXT("PAS DE COTE")
#define DOOM_CONTROL_FIRE DOOM_TEXT("TIRER")
#define DOOM_CONTROL_USE DOOM_TEXT("OUVRIR / ACTIVER")
#define DOOM_CONTROL_RUN DOOM_TEXT("COURIR")
#define DOOM_CONTROL_WEAPON DOOM_TEXT("ARME PRECEDENTE / SUIVANTE")
#define DOOM_CONTROLS_ROWS \
    {DOOM_TEXT("SOURIS : VISER ET TIRER"), 0}, \
    {DOOM_TEXT("1-7 : ARMES  TAB : CARTE"), 0}, \
    {DOOM_TEXT("ESC : OUVRIR / FERMER LE MENU"), 0}, \
    {DOOM_TEXT("ENTER : CHOISIR  BACKSPACE : RETOUR"), 0}, \
    {DOOM_TEXT("Y : OUI  N : NON"), 0}
#else
#define PRESSKEY DOOM_TEXT("press a key.")
#define PRESSYN DOOM_TEXT("press y or n.")
#define DOSY DOOM_TEXT("(press y to quit)")
#define DOOM_RETURN_TO_TITLE DOOM_TEXT("RETURN TO TITLE")
#define DOOM_CONTROLS_TITLE DOOM_TEXT("CONTROLS")
#define DOOM_CONTROL_MOVE DOOM_TEXT("Move forward / back")
#define DOOM_CONTROL_TURN DOOM_TEXT("Turn left / right")
#define DOOM_CONTROL_STRAFE DOOM_TEXT("Strafe left / right")
#define DOOM_CONTROL_FIRE DOOM_TEXT("Fire")
#define DOOM_CONTROL_USE DOOM_TEXT("Open doors / use switches")
#define DOOM_CONTROL_RUN DOOM_TEXT("Run")
#define DOOM_CONTROL_WEAPON DOOM_TEXT("Previous / next weapon")
#define DOOM_CONTROLS_ROWS \
    {DOOM_TEXT("Mouse: aim and fire"), 0}, \
    {DOOM_TEXT("1-7: weapons  Tab: map"), 0}, \
    {DOOM_TEXT("Esc: open / close menu"), 0}, \
    {DOOM_TEXT("Enter: select  Backspace: back"), 0}, \
    {DOOM_TEXT("Y: confirm  N: cancel"), 0}
#endif

#endif
