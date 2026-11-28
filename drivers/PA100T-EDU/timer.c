#include "../../nnix-os/kernel/device/types.h"
#include "../../nnix-os/kernel/device/timer.h"
#include <stdint.h>

/* PA100T-EDU 타이머 (DEV_TIMER, 블록 34). FPGA 모듈은 mmix-fpga/pseudo/timer/timer.pseudo.
 *   0x00 MICROS  리셋 이후 경과 µs, 64비트, 읽기 전용 */
typedef volatile struct {
    uint64_t micros;
} timer_regs_t;

static timer_regs_t* _timer = 0;

void timer_init(void) {
    const mmio_entry_t* e = mmio_find(DEV_TIMER);
    if (e) _timer = (timer_regs_t*)mmio_base(e->block);
}

void timer_get(int* sec_out, int* usec_out) {
    if (!_timer) timer_init();
    if (!_timer) {
        *sec_out  = 0;
        *usec_out = 0;
        return;
    }
    uint64_t us = _timer->micros;
    *sec_out  = (int)(us / 1000000);
    *usec_out = (int)(us % 1000000);
}
