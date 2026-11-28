#include "../../nnix-os/kernel/device/types.h"
#include "../../nnix-os/kernel/device/usb.h"
#include <stdint.h>

/*
 * FPGA USB HID 장치 MMIO 레이아웃 (블록 35, 각 필드 8바이트, 읽기 전용). 회로는 mmix-fpga/pseudo/usb/usb.pseudo.
 *
 *   offset 0x00  STATUS   [1:0]=장치 종류 (0=없음 1=키보드 2=마우스 3=게임패드)  [2]=연결·프로토콜 오류  [3]=코어 동작 중
 *   offset 0x08  AXES     [0]=왼쪽  [1]=오른쪽  [8]=위  [9]=아래
 *   offset 0x10  BUTTONS  [0]=a [1]=b [2]=c [3]=d [4]=w [5]=x [6]=y [7]=z [8]=p [9]=m
 *                         아케이드 패널 버튼 이름 (nnix-os/kernel/device/usb.h JOY_BTN_*)
 *                         p는 뗐다는 표시다. 뗀 뒤 1이 되고 BUTTONS를 읽으면 0이 된다
 *                         (3초 누름과 폴트 재시작에 쓰인 누름은 제외, mmix-fpga/pseudo/power/power.pseudo)
 *   offset 0x18  REPORT   마지막 HID 리포트 8바이트 (첫 바이트가 하위 8비트)
 *   offset 0x20  DEVICE   VID [15:0], PID [31:16], 인터페이스 class [39:32], subclass [47:40], protocol [55:48]
 *
 * AXES와 BUTTONS는 FPGA가 조이스틱 0079:0006의 리포트 배치(drivers/usb-joystick-arc-968/README.md)로 해석한 값이다.
 *
 * J11 핀 연결: 1=GND, 2=VDD_3V3(VBUS), 3=B20(D+), 4=A20(D-)
 */

typedef volatile struct {
    uint64_t status;
    uint64_t axes;
    uint64_t buttons;
} usb_hid_regs_t;

static usb_hid_regs_t* _usb = 0;

void usb_init(void) {
    const mmio_entry_t* e = mmio_find(DEV_USB);
    if (!e) return;
    _usb = (usb_hid_regs_t*)mmio_base(e->block);
}

int usb_joystick(joystick_t* out) {
    if (!_usb) usb_init();
    if (!_usb) return -1;

    if ((_usb->status & 3) != 3) return -1;  /* 장치 타입이 게임패드가 아님 */

    uint64_t ax = _usb->axes;
    uint64_t bt = _usb->buttons;

    out->axis_x  = (ax & 1) ? -128 : (ax & 2) ? 127 : 0;
    out->axis_y  = (ax & 0x100) ? -128 : (ax & 0x200) ? 127 : 0;
    out->buttons = (uint32_t)bt;
    return 0;
}
