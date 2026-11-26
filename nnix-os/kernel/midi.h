#ifndef _MIDI_H
#define _MIDI_H

// MIDI 단문 메시지를 OPL3 레지스터 쓰기로 바꾸는 소프트웨어 신디사이저.
// 장치 접근은 device/opl.h의 opl_write만 쓴다. 악기 정의는 DMX GENMIDI lump이고 앱이 넘긴다.

// GENMIDI lump("#OPL_II#" 헤더 + 악기 175개)를 복사해 두고 OPL3를 초기화한다. 성공 0, 형식 오류 -1.
int midi_set_patches(const void* genmidi, long len);

// MIDI 단문 메시지 하나를 처리한다. msg = status | data1 << 8 | data2 << 16.
// 악기 정의를 받기 전에는 무시한다. 성공 0, 악기 정의 없음 -1.
int midi_write(unsigned long msg);

#endif
