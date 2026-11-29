#ifndef L_CONTROLS_H
#define L_CONTROLS_H

#if defined(DOOM_LANGUAGE_KOREAN)
#define PRESSKEY DOOM_TEXT("계속하려면 A 버튼을 누르세요.")
#define PRESSYN DOOM_TEXT("A: 확인  B: 취소")
#define DOSY DOOM_TEXT("A: 종료  B: 취소")
#define DOOM_TITLE_PROMPT DOOM_TEXT("메뉴를 열려면 P 버튼을 누르세요.")
#define DOOM_RETURN_TO_TITLE DOOM_TEXT("타이틀로 돌아가기")
#define DOOM_CONTROLS_TITLE DOOM_TEXT("조작법")
#define PANEL_STICK_SETTING DOOM_TEXT("스틱 좌우 동작")
#define PANEL_STICK_TURN DOOM_TEXT("회전")
#define PANEL_STICK_STRAFE DOOM_TEXT("좌우 이동")
#define DOOM_CONTROLS_ROWS \
    {DOOM_TEXT("스틱 상하: 전진 / 후진"), DOOM_TEXT("A: 발사")}, \
    {doom_panel_stick_strafe ? DOOM_TEXT("스틱 좌우: 좌우 이동") : DOOM_TEXT("스틱 좌우: 회전"), DOOM_TEXT("B: 달리기")}, \
    {doom_panel_stick_strafe ? DOOM_TEXT("X + 스틱 좌우: 회전") : DOOM_TEXT("X + 스틱 좌우: 좌우 이동"), DOOM_TEXT("W: 문 / 스위치")}, \
    {DOOM_TEXT("C / D: 좌우 이동"), DOOM_TEXT("Y / Z: 이전 / 다음 무기")}, \
    {DOOM_TEXT("M: 지도"), DOOM_TEXT("P: 메뉴")}, \
    {0, 0}, \
    {DOOM_TEXT("지도"), 0}, \
    {DOOM_TEXT("스틱: 지도 이동"), DOOM_TEXT("A / B: 확대 / 축소")}, \
    {DOOM_TEXT("C: 전체 지도"), DOOM_TEXT("W: 격자")}, \
    {DOOM_TEXT("X / Y: 표시 / 지우기"), DOOM_TEXT("M: 지도 닫기")}, \
    {0, 0}, \
    {DOOM_TEXT("메뉴"), 0}, \
    {DOOM_TEXT("스틱 상하: 항목 이동"), DOOM_TEXT("A: 선택 / 확인")}, \
    {DOOM_TEXT("스틱 좌우: 설정 변경"), DOOM_TEXT("B: 뒤로 / 취소  P: 닫기")}
#elif defined(FRENCH)
#define PRESSKEY DOOM_TEXT("APPUYEZ SUR A POUR CONTINUER.")
#define PRESSYN DOOM_TEXT("A : OUI  B : NON")
#define DOSY DOOM_TEXT("A : QUITTER  B : ANNULER")
#define DOOM_TITLE_PROMPT DOOM_TEXT("P : OUVRIR LE MENU")
#define DOOM_RETURN_TO_TITLE DOOM_TEXT("RETOUR AU TITRE")
#define DOOM_CONTROLS_TITLE DOOM_TEXT("COMMANDES")
#define PANEL_STICK_SETTING DOOM_TEXT("LEVIER HORIZONTAL")
#define PANEL_STICK_TURN DOOM_TEXT("ROTATION")
#define PANEL_STICK_STRAFE DOOM_TEXT("PAS DE COTE")
#define DOOM_CONTROLS_ROWS \
    {DOOM_TEXT("HAUT / BAS : AVANCER / RECULER"), DOOM_TEXT("A : TIRER")}, \
    {doom_panel_stick_strafe ? DOOM_TEXT("LEVIER HORIZONTAL : PAS DE COTE") : DOOM_TEXT("LEVIER HORIZONTAL : ROTATION"), DOOM_TEXT("B : COURIR")}, \
    {doom_panel_stick_strafe ? DOOM_TEXT("X + LEVIER : ROTATION") : DOOM_TEXT("X + LEVIER : PAS DE COTE"), DOOM_TEXT("W : UTILISER")}, \
    {DOOM_TEXT("C / D : PAS DE COTE"), DOOM_TEXT("Y / Z : CHANGER D'ARME")}, \
    {DOOM_TEXT("M : CARTE"), DOOM_TEXT("P : MENU")}, \
    {0, 0}, \
    {DOOM_TEXT("CARTE"), 0}, \
    {DOOM_TEXT("LEVIER : DEPLACER"), DOOM_TEXT("A / B : ZOOM + / -")}, \
    {DOOM_TEXT("C : CARTE ENTIERE"), DOOM_TEXT("W : GRILLE")}, \
    {DOOM_TEXT("X / Y : POSER / EFFACER"), DOOM_TEXT("M : FERMER LA CARTE")}, \
    {0, 0}, \
    {DOOM_TEXT("MENU"), 0}, \
    {DOOM_TEXT("HAUT / BAS : CHOISIR"), DOOM_TEXT("A : VALIDER")}, \
    {DOOM_TEXT("GAUCHE / DROITE : REGLER"), DOOM_TEXT("B : ANNULER  P : FERMER")}
#else
#define PRESSKEY DOOM_TEXT("Press A to continue.")
#define PRESSYN DOOM_TEXT("A: confirm  B: cancel")
#define DOSY DOOM_TEXT("A: quit  B: cancel")
#define DOOM_TITLE_PROMPT DOOM_TEXT("Press P to open the menu.")
#define DOOM_RETURN_TO_TITLE DOOM_TEXT("RETURN TO TITLE")
#define DOOM_CONTROLS_TITLE DOOM_TEXT("CONTROLS")
#define PANEL_STICK_SETTING DOOM_TEXT("STICK LEFT / RIGHT")
#define PANEL_STICK_TURN DOOM_TEXT("TURN")
#define PANEL_STICK_STRAFE DOOM_TEXT("STRAFE")
#define DOOM_CONTROLS_ROWS \
    {DOOM_TEXT("Stick up/down: forward / back"), DOOM_TEXT("A: fire")}, \
    {doom_panel_stick_strafe ? DOOM_TEXT("Stick left/right: strafe") : DOOM_TEXT("Stick left/right: turn"), DOOM_TEXT("B: run")}, \
    {doom_panel_stick_strafe ? DOOM_TEXT("X + stick left/right: turn") : DOOM_TEXT("X + stick left/right: strafe"), DOOM_TEXT("W: use")}, \
    {DOOM_TEXT("C / D: strafe"), DOOM_TEXT("Y / Z: previous / next weapon")}, \
    {DOOM_TEXT("M: map"), DOOM_TEXT("P: menu")}, \
    {0, 0}, \
    {DOOM_TEXT("MAP"), 0}, \
    {DOOM_TEXT("Stick: pan"), DOOM_TEXT("A / B: zoom in / out")}, \
    {DOOM_TEXT("C: full map"), DOOM_TEXT("W: grid")}, \
    {DOOM_TEXT("X / Y: mark / clear"), DOOM_TEXT("M: close map")}, \
    {0, 0}, \
    {DOOM_TEXT("MENU"), 0}, \
    {DOOM_TEXT("Stick up/down: select"), DOOM_TEXT("A: select / confirm")}, \
    {DOOM_TEXT("Stick left/right: adjust"), DOOM_TEXT("B: back / cancel  P: close")}
#endif

#endif
