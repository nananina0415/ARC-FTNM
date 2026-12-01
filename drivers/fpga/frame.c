#include "../../nnix-os/kernel/device/types.h"
#include "../../nnix-os/kernel/device/frame.h"
#include <stdint.h>
#include <stdlib.h>

/* 프레임 변환기 (DEV_FRAME, 64블록). 블록 0~15 원본 창, 16 레지스터, 32~47 글자 마스크 창 */
#define FRAME_REGISTER_BLOCK 16
#define FRAME_MASK_BLOCK     32
#define FRAME_PALETTE_OFFSET 0x800
#define FRAME_BYTES          (HDMI_WIDTH * HDMI_HEIGHT * 3)
#define FRAME_ALIGN          32  /* 변환기가 32바이트 beat로 쓴다 */
#define FRAME_TARGETS        3

#define FRAME_STATUS_READY   0x1
#define FRAME_STATUS_COPYING 0x2
#define FRAME_STATUS_NEXT(s) (((s) >> 8) & 3)

typedef volatile struct {
    uint64_t ctrl;                    /* 쓰기 bit0: 시작. 읽기: FRAME_STATUS_* */
    uint64_t target[FRAME_TARGETS];   /* 출력 버퍼 RAM 주소 */
    uint64_t left;                    /* 그림 가로 범위 [left, right) */
    uint64_t right;
    uint64_t top;                     /* 그림 세로 범위 [top, bottom) */
    uint64_t bottom;
} frame_regs_t;

static frame_regs_t*      _regs = 0;
static volatile uint64_t* _palette;
static uint8_t*           _screen;
static uint8_t*           _mask;
static uint8_t*           _target[FRAME_TARGETS];

int frame_init(void) {
    if (_regs) return 0;
    const mmio_entry_t* e = mmio_find(DEV_FRAME);
    if (!e) return -1;

    void* raw[FRAME_TARGETS];
    for (int i = 0; i < FRAME_TARGETS; i++) {
        raw[i] = malloc(FRAME_BYTES + FRAME_ALIGN - 1);
        if (!raw[i]) {
            while (i--) free(raw[i]);
            return -1;
        }
        _target[i] = (uint8_t*)(((uintptr_t)raw[i] + FRAME_ALIGN - 1) & ~(uintptr_t)(FRAME_ALIGN - 1));
    }

    unsigned long base = mmio_base(e->block);
    _screen  = (uint8_t*)base;
    _regs    = (frame_regs_t*)(base + ((unsigned long)FRAME_REGISTER_BLOCK << 12));
    _palette = (volatile uint64_t*)((uintptr_t)_regs + FRAME_PALETTE_OFFSET);
    _mask    = (uint8_t*)(base + ((unsigned long)FRAME_MASK_BLOCK << 12));

    for (int i = 0; i < FRAME_TARGETS; i++)
        _regs->target[i] = (uint64_t)(uintptr_t)_target[i];
    _regs->left   = HDMI_LETTERBOX_LEFT;
    _regs->right  = HDMI_WIDTH - HDMI_LETTERBOX_RIGHT;
    _regs->top    = HDMI_LETTERBOX_TOP;
    _regs->bottom = HDMI_HEIGHT - HDMI_LETTERBOX_BOTTOM;

    /* 마스크는 리셋으로 지워지지 않는다. 앞 실행이 남긴 표시를 지운다 */
    for (int y = 0; y < HDMI_HEIGHT; y++) {
        volatile uint64_t* row = (volatile uint64_t*)(_mask + y * FRAME_MASK_STRIDE);
        for (int o = 0; o < HDMI_WIDTH / 64; o++)
            row[o] = 0;
    }
    return 0;
}

uint8_t* frame_screen(void) { return _screen; }
uint8_t* frame_mask(void)   { return _mask; }

uint8_t* frame_target(void) {
    uint64_t status;
    while (!((status = _regs->ctrl) & FRAME_STATUS_READY));
    return _target[FRAME_STATUS_NEXT(status)];
}

void frame_present(const uint8_t* palette) {
    while (!(_regs->ctrl & FRAME_STATUS_READY));
    for (int i = 0; i < 256; i++)
        _palette[i] = ((uint64_t)palette[i * 3] << 16) | ((uint64_t)palette[i * 3 + 1] << 8) | palette[i * 3 + 2];
    _regs->ctrl = 1;
    while (_regs->ctrl & FRAME_STATUS_COPYING);
}
