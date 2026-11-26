#ifndef _DEVICE_OPL_H
#define _DEVICE_OPL_H

#include "types.h"

/* OPL3 FM 합성기 초기화 */
extern void opl_init(void);

/* OPL3 레지스터 쓰기. 성공 0, 미지원 -1.
 * reg: 9비트 레지스터 주소 (bit8=보조 뱅크), data: 8비트 값.
 * MIDI 음악은 커널 midi.c가 이 함수로 레지스터를 쓴다. */
extern int opl_write(unsigned int reg, unsigned int data);

#endif /* _DEVICE_OPL_H */
