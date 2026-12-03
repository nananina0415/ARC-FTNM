#ifndef _DEVICE_RENDER_H
#define _DEVICE_RENDER_H

#include "types.h"
#include <stdint.h>

// 렌더 가속기(FPGA 내부, mmix-fpga/pseudo/render/render.pseudo). 프레임 변환기 원본 창(device/frame.h)에
// 둠의 기둥(R_DrawColumn), 가로 span(R_DrawSpan), 화면 어둡게 하기(V_DarkenScreen)를 한 클록에 화소 하나씩 그린다.
// 명령은 종류마다 FIFO에 쌓이고 세 코어는 따로 돈다. 쓰는 화소가 겹치거나 CPU가 원본 창을 읽고 쓰기 전에는 render_wait로 기다린다.
// 넣기는 FIFO에 자리가 날 때까지 MMIO 응답이 늦어질 뿐 따로 기다릴 필요가 없다.

#define RENDER_ID          0x52454E44  // id 레지스터 값
#define RENDER_COLORMAPS   34          // colormap 수(각 256바이트)
#define RENDER_ROW_CELLS   10          // 원본 창 한 줄의 32바이트 칸 수(320 / 32)

typedef volatile struct {
    uint64_t status;        // 0x000 읽기: bit0 기둥, bit1 span, bit2 어둡게 하기 코어가 일하는 중
    uint64_t id;            // 0x008 읽기: RENDER_ID
    uint64_t shade_index;   // 0x010 colormap octa 번호
    uint64_t shade_data;    // 0x018 colormap octa. 쓰면 번호가 1 늘어난다
    uint64_t _pad0[28];
    uint64_t column_a;      // 0x100 [0..30] 원본 주소, [32..48] 목적지, [48..56] 화소 수, [56..62] colormap 번호
    uint64_t column_push;   // 0x108 [0..23] frac, [32..55] step
    uint64_t _pad1[30];
    uint64_t span_a;        // 0x200 [0..30] flat 주소, [32..48] 목적지, [48..57] 화소 수, [58..64] colormap 번호
    uint64_t span_b;        // 0x208 [0..22] xfrac, [32..54] yfrac
    uint64_t span_push;     // 0x210 [0..22] xstep, [32..54] ystep
    uint64_t _pad2[29];
    uint64_t darken_push;   // 0x300 [0..11] 시작 칸, [16..22] colormap 번호
} render_regs_t;

// 장치를 찾고 id를 확인한다. 장치가 없으면 0
extern render_regs_t* render_init(void);

// colormap 표(RENDER_COLORMAPS × 256바이트)를 올린다. 번호 n은 maps + n × 256이다
static inline void render_load_colormaps(render_regs_t* r, const uint8_t* maps) {
    r->shade_index = 0;
    for (int i = 0; i < RENDER_COLORMAPS * 256; i += 8) {
        uint64_t v = 0;
        for (int k = 0; k < 8; k++)
            v = (v << 8) | maps[i + k];
        r->shade_data = v;
    }
}

// 기둥 하나: 화소 i(0 ≤ i < count)에 screen[dest + 320i] = colormap[map][source[((frac + i × step) >> 16) & 127]]
static inline void render_column(render_regs_t* r, const void* source, unsigned dest, unsigned count, unsigned map,
                                 uint32_t frac, uint32_t step) {
    r->column_a = ((uint64_t)(uintptr_t)source & 0x3FFFFFFF) | ((uint64_t)dest << 32) | ((uint64_t)count << 48) |
                  ((uint64_t)map << 56);
    r->column_push = (frac & 0x7FFFFF) | ((uint64_t)(step & 0x7FFFFF) << 32);
}

// span 하나: 화소 i에 screen[dest + i] = colormap[map][flat[((yfrac >> 10) & 0xFC0) | ((xfrac >> 16) & 63)]],
// 그 뒤 xfrac += xstep, yfrac += ystep
static inline void render_span(render_regs_t* r, const void* flat, unsigned dest, unsigned count, unsigned map,
                               uint32_t xfrac, uint32_t yfrac, uint32_t xstep, uint32_t ystep) {
    r->span_a = ((uint64_t)(uintptr_t)flat & 0x3FFFFFFF) | ((uint64_t)dest << 32) | ((uint64_t)count << 48) |
                ((uint64_t)map << 58);
    r->span_b = (xfrac & 0x3FFFFF) | ((uint64_t)(yfrac & 0x3FFFFF) << 32);
    r->span_push = (xstep & 0x3FFFFF) | ((uint64_t)(ystep & 0x3FFFFF) << 32);
}

// 줄 top부터 화면 끝까지 screen[i] = colormap[map][screen[i]]
static inline void render_darken(render_regs_t* r, unsigned top, unsigned map) {
    r->darken_push = (uint64_t)(top * RENDER_ROW_CELLS) | ((uint64_t)map << 16);
}

// 넣은 명령을 모두 그릴 때까지 기다린다
static inline void render_wait(render_regs_t* r) {
    while (r->status & 7);
}

#endif
