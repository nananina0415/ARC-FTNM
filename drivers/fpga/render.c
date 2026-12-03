#include "../../nnix-os/kernel/device/types.h"
#include "../../nnix-os/kernel/device/render.h"

/* 렌더 가속기 (DEV_RENDER, 1블록). 레지스터 배치는 device/render.h의 render_regs_t */

static render_regs_t* _regs = 0;

render_regs_t* render_init(void) {
    if (_regs) return _regs;
    const mmio_entry_t* e = mmio_find(DEV_RENDER);
    if (!e) return 0;
    render_regs_t* r = (render_regs_t*)mmio_base(e->block);
    if ((r->id & 0xFFFFFFFF) != RENDER_ID) return 0;
    _regs = r;
    return _regs;
}
