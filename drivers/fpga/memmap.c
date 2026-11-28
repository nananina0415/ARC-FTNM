#include "../../nnix-os/kernel/device/types.h"

// FPGA 내부 장치 MMIO 블록 (상위 주소에서 할당, 보드 MMIO와 충돌 없음)
#define FPGA_BLOCK_OPL       0xFFFF
#define FPGA_BLOCK_AUDIO_MIX 0xFFFE
#define FPGA_BLOCK_SYS       0xFFFD

const mmio_entry_t CHIP_MEMMAP[] = {
    { FPGA_BLOCK_OPL,       1, DEV_OPL   },  // OPL3 FM 합성기
    { FPGA_BLOCK_AUDIO_MIX, 1, DEV_AUDIO },  // 오디오 믹서 + SFX DMA
    { FPGA_BLOCK_SYS,       1, DEV_SYS   },  // 시스템 제어 (부트 겹침, 폴트, 꺼짐)
    { 0, 0, DEV_NONE },
};
