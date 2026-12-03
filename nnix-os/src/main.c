#include "fatfs/ff.h"
#include "proc.h"
#include "sys.h"
#include "device/hdmi.h"
#include "device/usb.h"
#include <stdint.h>
#include <string.h>

/* ── 앱 목록 상수 ──────────────────────────────────────────────── */
#define MAX_APPS      32
#define MAX_ARGC      16
#define LINK_CONTENT  256

/* ── 폰트·스케일 ─────────────────────────────────────────────── */
#define FONT_W        8
#define FONT_H        16
#define ITEM_SCALE    1
#define TITLE_SCALE   2
#define CHAR_W        (FONT_W * ITEM_SCALE)
#define CHAR_H        (FONT_H * ITEM_SCALE)

/* ── 박스 레이아웃 ─────────────────────────────────────────────── */
#define VISIBLE_ROWS  8
#define BOX_INNER_PX  320                                    /* 내부 너비(픽셀) 고정 */
#define BOX_PAD_PX    4                                      /* 상하 내부 여백 */
#define BOX_W         (BOX_INNER_PX + 2)
#define BOX_H         (VISIBLE_ROWS * CHAR_H + BOX_PAD_PX * 2 + 2)
#define BOX_X         ((HDMI_WIDTH  - BOX_W) / 2)

/* ── 타이틀 ─────────────────────────────────────────────────────── */
#define TITLE_STR     "NNIX on MMIX"
#define TITLE_LEN     12                                     /* strlen(TITLE_STR) */
#define TITLE_CW      (FONT_W * TITLE_SCALE)
#define TITLE_CH      (FONT_H * TITLE_SCALE)
#define TITLE_PX_W    (TITLE_LEN * TITLE_CW)
#define TITLE_X       ((HDMI_WIDTH - TITLE_PX_W) / 2)

/* ── 수직 레이아웃 ───────────────────────────────────────────────── */
#define TITLE_GAP     16
#define BOX_GAP       16
#define TOTAL_H       (TITLE_CH + TITLE_GAP + BOX_H + BOX_GAP + 2 * CHAR_H)
#define LAYOUT_TOP    ((HDMI_HEIGHT - TOTAL_H) / 2)
#define TITLE_Y       LAYOUT_TOP
#define BOX_Y         (TITLE_Y + TITLE_CH + TITLE_GAP)
#define BOX_INNER_X   (BOX_X + 1)
#define BOX_INNER_Y   (BOX_Y + 1 + BOX_PAD_PX)
#define HINT_Y        (BOX_Y + BOX_H + BOX_GAP)

/* ── 타입 ─────────────────────────────────────────────────────── */
typedef struct {
    char filename[FF_LFN_BUF];
    int  is_link;
} app_entry_t;

/* ── Unifont 8×16 (ASCII 32-127) ──────────────────────────────── */
#include "unifont.h"

/* ── 정적 스토리지 ─────────────────────────────────────────────── */
// 화면 버퍼 2개를 번갈아 쓴다. 화면에 나가지 않는 쪽(back)에 그린 뒤 hdmi_present로 전환한다.
// 각 버퍼에 그려 둔 선택·스크롤 위치를 기억해 두고, 다음에 그 버퍼에 그릴 때 달라진 목록 줄만 다시 그린다.
static uint8_t     fbs[2][HDMI_HEIGHT * HDMI_WIDTH * 3] __attribute__((aligned(HDMI_FRAME_ALIGN)));
static uint8_t*    fb;              // 지금 그리는 버퍼
static int         back;            // 다음에 그릴 버퍼 번호
static int         drawn_sel[2];
static int         drawn_scroll[2];
static app_entry_t apps[MAX_APPS];
static int         app_count;
static int         sel;
static int         scroll_top;
static char        link_buf[LINK_CONTENT];
static char*       link_argv[MAX_ARGC];

/* ── 문자열 유틸 ─────────────────────────────────────────────── */
static const char* str_dot(const char* s)
{
    while (*s && *s != '.') s++;
    return s;   /* '.' 또는 '\0' 위치 */
}

static int str_icmp(const char* a, const char* b)
{
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca -= 32;
        if (cb >= 'a' && cb <= 'z') cb -= 32;
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

/* ── 디렉터리 스캔 ────────────────────────────────────────────── */
// 이름.link.app 또는 이름.app만 탐지. 이름에 점(.)이 들어가면 안 됨.
static void scan_apps(void)
{
    DIR     dir;
    FILINFO fi;
    app_count = 0;
    if (f_opendir(&dir, "/") != FR_OK) return;
    while (app_count < MAX_APPS) {
        if (f_readdir(&dir, &fi) != FR_OK || fi.fname[0] == '\0') break;
        if (fi.fattrib & AM_DIR) continue;
        const char* dot = str_dot(fi.fname);
        if (*dot == '\0') continue;
        if (str_icmp(dot + 1, "link.app") == 0)
            apps[app_count].is_link = 1;
        else if (str_icmp(dot + 1, "app") == 0)
            apps[app_count].is_link = 0;
        else
            continue;

        strncpy(apps[app_count].filename, fi.fname, FF_LFN_BUF - 1);
        apps[app_count].filename[FF_LFN_BUF - 1] = '\0';
        app_count++;
    }
    f_closedir(&dir);
}

/* ── 렌더링 ─────────────────────────────────────────────────── */
// 메뉴는 HDMI_WIDTH×HDMI_HEIGHT 논리 좌표로 그리고 레터박스 안 영역에 옮긴다(device/letterbox.h).
// 가로는 왼쪽 레터박스만큼 밀고 오른쪽 레터박스에서 멈춘다. 세로는 letterbox_y로 줄이며,
// 논리 줄마다 화면 줄 하나에 그리므로 같은 화면 줄에 모이는 논리 줄은 겹쳐 그린다(LETTERBOX_MERGE와 같은 결과).
#define PICTURE_RIGHT (HDMI_WIDTH - HDMI_LETTERBOX_RIGHT)
#define SCREEN_X(x)   (HDMI_LETTERBOX_LEFT + (x))
#define SCREEN_Y(y)   letterbox_y(y)

static void fb_plot(int x, int y, uint8_t r, uint8_t g, uint8_t b)
{
    int px = SCREEN_X(x);
    if (x < 0 || px >= PICTURE_RIGHT || (unsigned)y >= HDMI_HEIGHT) return;
    int i = (SCREEN_Y(y) * HDMI_WIDTH + px) * 3;
    fb[i] = r; fb[i+1] = g; fb[i+2] = b;
}

static void fb_fill_rect(int x, int y, int w, int h,
                          uint8_t r, uint8_t g, uint8_t b)
{
    int left  = SCREEN_X(x < 0 ? 0 : x);
    int right = SCREEN_X(x + w) < PICTURE_RIGHT ? SCREEN_X(x + w) : PICTURE_RIGHT;
    for (int ly = y; ly < y + h; ly++) {
        if ((unsigned)ly >= HDMI_HEIGHT) continue;
        uint8_t* row = fb + SCREEN_Y(ly) * HDMI_WIDTH * 3;
        for (int px = left; px < right; px++) {
            row[px * 3] = r; row[px * 3 + 1] = g; row[px * 3 + 2] = b;
        }
    }
}

static void fb_putchar_s(int x, int y, char c, int scale,
                          uint8_t r, uint8_t g, uint8_t b)
{
    if (c < 32 || c > 127) c = ' ';
    const uint8_t* glyph = _font[(uint8_t)c - 32];
    for (int gy = 0; gy < FONT_H; gy++)
        for (int gx = 0; gx < FONT_W; gx++) {
            if (!(glyph[gy] & (0x80u >> gx))) continue;
            for (int sy = 0; sy < scale; sy++)
                for (int sx = 0; sx < scale; sx++)
                    fb_plot(x + gx * scale + sx, y + gy * scale + sy, r, g, b);
        }
}

static void fb_puts_s(int x, int y, const char* s, int scale,
                       uint8_t r, uint8_t g, uint8_t b)
{
    while (*s) { fb_putchar_s(x, y, *s++, scale, r, g, b); x += FONT_W * scale; }
}

static void fb_puts_todot_s(int x, int y, const char* s, int scale,
                              uint8_t r, uint8_t g, uint8_t b)
{
    const char* end = str_dot(s);
    while (s < end) { fb_putchar_s(x, y, *s++, scale, r, g, b); x += FONT_W * scale; }
}

static void fb_puts_center(int y, const char* s, int scale,
                            uint8_t r, uint8_t g, uint8_t b)
{
    int x = (HDMI_WIDTH - (int)strlen(s) * FONT_W * scale) / 2;
    fb_puts_s(x, y, s, scale, r, g, b);
}

/* 직전 실행이 크래시로 끝나 커널이 nnix를 다시 실행했으면 원인을 우상단에 표시한다 (sys.h CRASH_*). */
#define CRASH_MARGIN  4

static const char* crash_text(long cause)
{
    switch (cause) {
    case CRASH_NONE:          return 0;
    case CRASH_MEMORY_LAYOUT: return "CRASH: memory layout";
    default:                  return "CRASH: unknown";
    }
}

static void render_crash(void)
{
    const char* s = crash_text(_crash_cause);
    if (!s) return;
    int x = HDMI_WIDTH - (int)strlen(s) * CHAR_W - CRASH_MARGIN;
    fb_puts_s(x, CRASH_MARGIN, s, ITEM_SCALE, 0xFF, 0x40, 0x40);
}

/* 목록 칸(slot)의 y 좌표 */
static int row_y(int slot) { return BOX_INNER_Y + slot * CHAR_H; }

/* 목록 칸 하나의 내용을 그린다(배경은 지우지 않는다). 칸 구성은 scroll_top과 sel로 정해진다. */
static void draw_row(int slot)
{
    int ry = row_y(slot);
    if (app_count == 0) {
        if (slot == 0)
            fb_puts_s(BOX_INNER_X + 4, ry, "No apps found.", ITEM_SCALE, 0x80, 0x80, 0x80);
        return;
    }
    int td    = (scroll_top > 0);
    int cap   = VISIBLE_ROWS - td;
    int bd    = (scroll_top + cap < app_count);
    int shown = cap - bd;

    if ((td && slot == 0) || (bd && slot == td + shown)) {
        fb_puts_s(BOX_INNER_X + 4, ry, "...", ITEM_SCALE, 0x80, 0x80, 0x80);
        return;
    }
    int i   = slot - td;
    int idx = scroll_top + i;
    if (i < 0 || i >= shown || idx >= app_count) return;
    if (idx == sel) {
        fb_fill_rect(BOX_INNER_X, ry, BOX_INNER_PX, CHAR_H, 0xFF, 0xFF, 0xFF);
        fb_puts_todot_s(BOX_INNER_X + 4, ry, apps[idx].filename, ITEM_SCALE, 0x10, 0x10, 0x10);
    } else {
        fb_puts_todot_s(BOX_INNER_X + 4, ry, apps[idx].filename, ITEM_SCALE, 0xC0, 0xC0, 0xC0);
    }
}

/* dirty 비트가 켜진 목록 칸을 다시 그린다.
 * 세로를 줄여 그리면 이웃 칸이 화면 줄 하나를 나눠 쓸 수 있다. 그래서 지운 칸의 위아래 칸 내용도
 * 위에서부터 다시 그려, 전체를 그릴 때와 같은 순서(배경 → 칸 순서대로 내용)가 되게 한다. */
static void redraw_rows(unsigned dirty)
{
    unsigned touch = dirty | (dirty << 1) | (dirty >> 1);
    for (int s = 0; s < VISIBLE_ROWS; s++)
        if (dirty & (1u << s))
            fb_fill_rect(BOX_INNER_X, row_y(s), BOX_INNER_PX, CHAR_H, 0x10, 0x10, 0x10);
    for (int s = 0; s < VISIBLE_ROWS; s++)
        if (touch & (1u << s)) draw_row(s);
}

/* 버퍼 하나에 화면 전체를 그린다 */
static void render_full(void)
{
    /* 논리 화면 전체는 배경색, 레터박스는 검게 */
    memset(fb, 0, sizeof(fbs[0]));
    fb_fill_rect(0, 0, HDMI_WIDTH, HDMI_HEIGHT, 0x10, 0x10, 0x10);
    render_crash();

    /* 타이틀 */
    fb_puts_s(TITLE_X, TITLE_Y, TITLE_STR, TITLE_SCALE, 0xFF, 0xA0, 0x00);

    /* 박스 테두리 */
    fb_fill_rect(BOX_X,             BOX_Y,             BOX_W, 1,     0x60, 0x60, 0x60);
    fb_fill_rect(BOX_X,             BOX_Y + BOX_H - 1, BOX_W, 1,     0x60, 0x60, 0x60);
    fb_fill_rect(BOX_X,             BOX_Y,             1,     BOX_H, 0x60, 0x60, 0x60);
    fb_fill_rect(BOX_X + BOX_W - 1, BOX_Y,             1,     BOX_H, 0x60, 0x60, 0x60);

    for (int s = 0; s < VISIBLE_ROWS; s++) draw_row(s);

    /* 힌트 */
    fb_puts_center(HINT_Y, "Stick Up/Down: Move   A: Run",
                   ITEM_SCALE, 0x60, 0x60, 0x60);
    fb_puts_center(HINT_Y + CHAR_H, "Hold P for 3s: Power off",
                   ITEM_SCALE, 0x60, 0x60, 0x60);
}

/* sel이 들어 있는 목록 칸 번호 */
static int sel_slot(int s, int top) { return s - top + (top > 0); }

/* 처음 화면: 두 버퍼에 모두 그리고 0번을 내보낸다 */
static void render_init(void)
{
    for (int b = 0; b < 2; b++) {
        fb = fbs[b];
        render_full();
        drawn_sel[b]    = sel;
        drawn_scroll[b] = scroll_top;
    }
    hdmi_present(fbs[0], HDMI_WIDTH, HDMI_HEIGHT);
    back = 1;
}

/* back 버퍼에서 그 버퍼에 그려 둔 상태와 달라진 목록 칸만 고치고 화면을 그 버퍼로 바꾼다.
 * 전환은 HDMI가 다음 수직 공백에 반영한다. 선택은 스틱을 새로 밀 때만 바뀌므로 다음에 그릴 때는 전환이 끝나 있다. */
static void render_menu(void)
{
    fb = fbs[back];
    unsigned dirty;
    if (drawn_scroll[back] != scroll_top)
        dirty = (1u << VISIBLE_ROWS) - 1;
    else
        dirty = (1u << sel_slot(drawn_sel[back], scroll_top))
              | (1u << sel_slot(sel, scroll_top));
    redraw_rows(dirty);
    drawn_sel[back]    = sel;
    drawn_scroll[back] = scroll_top;
    hdmi_present(fb, HDMI_WIDTH, HDMI_HEIGHT);
    back ^= 1;
}

/* ── 스크롤 조정 ─────────────────────────────────────────────── */
static void adjust_scroll(void)
{
    /* sel이 창 아래로 벗어나면 scroll_top을 올림 */
    while (1) {
        int td    = (scroll_top > 0);
        int cap   = VISIBLE_ROWS - td;
        int bd    = (scroll_top + cap < app_count);
        int shown = cap - bd;
        if (sel <= scroll_top + shown - 1) break;
        scroll_top++;
    }
    /* sel이 창 위로 벗어나면 scroll_top을 내림 */
    if (sel < scroll_top) scroll_top = sel;
}

/* ── .link.app 파싱 및 실행 ──────────────────────────────────── */
static void exec_link(app_entry_t* e)
{
    /* 링크파일 클러스터 번호 취득 */
    FIL  fil;
    if (f_open(&fil, e->filename, FA_READ) != FR_OK) return;
    long link_cluster = (long)fil.obj.sclust;
    /* 링크파일 첫 줄 = 실행파일 이름 */
    UINT br;
    f_read(&fil, link_buf, LINK_CONTENT - 1, &br);
    f_close(&fil);
    link_buf[br] = '\0';
    char* p = link_buf;
    while (*p == ' ' || *p == '\t') p++;
    char* exe = p;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
    if (*p) *p = '\0';
    if (exe[0] == '\0') return;

    /* 실행파일 클러스터 번호 취득 */
    if (f_open(&fil, exe, FA_READ) != FR_OK) return;
    long exe_cluster = (long)fil.obj.sclust;
    f_close(&fil);

    proc_execve(exe_cluster, link_cluster, 0, CRASH_NONE);  // 메뉴에서 실행하면 크래시 횟수를 새로 센다
}

static void exec_app(app_entry_t* e)
{
    FIL fil;
    if (f_open(&fil, e->filename, FA_READ) != FR_OK) return;
    long exe_cluster = (long)fil.obj.sclust;
    f_close(&fil);
    proc_execve(exe_cluster, 0, 0, CRASH_NONE);
}

/* ── 진입점 ─────────────────────────────────────────────────── */
int main(void)
{
    // 커널이 마운트한 파일 시스템을 앱 목록 탐색에도 쓴다. 따로 마운트하면 커널 쪽 작업 영역이 바뀐다.
    kernel_init_fs();
    kernel_init_video();
    scan_apps();

    sel = 0;
    scroll_top = 0;
    render_init();
    // 부팅 완료: BIOS가 켠 동작 중 비프를 끄고 두 번 울린다
    sys_beep(2, 0);

    joystick_t prev = {0, 0, 0};
    for (;;) {
        joystick_t js;
        if (usb_joystick(&js) != 0) {
            prev.axis_y  = 0;
            prev.buttons = 0;
            continue;
        }

        int up   = (js.axis_y < -64) && !(prev.axis_y < -64);
        int down = (js.axis_y >  64) && !(prev.axis_y >  64);
        int ok   = (js.buttons & JOY_BTN_A) && !(prev.buttons & JOY_BTN_A);
        prev = js;

        // 양 끝에서 더 가면 반대쪽 끝으로 돈다
        if ((up || down) && app_count > 1) {
            if (up)   sel = (sel > 0) ? sel - 1 : app_count - 1;
            if (down) sel = (sel < app_count - 1) ? sel + 1 : 0;
            adjust_scroll();
            render_menu();
        }
        if (ok   && app_count > 0) {
            if (apps[sel].is_link) exec_link(&apps[sel]);
            else                   exec_app(&apps[sel]);
        }
    }
}
