#ifndef _SYS_H
#define _SYS_H

// 앱과 OS가 정적 링크해 직접 호출하는 커널 API.
// 함수마다 syscall.h의 SC_* 번호 하나에 대응한다. 반환값 규약도 같다.

#include <stdint.h>
#include "device/usb.h"

// 처음 호출할 때 한 번만 초기화한다. 커널 함수들이 필요할 때 스스로 부른다.
void kernel_init_fs(void);     // SD 카드 FAT 마운트
void kernel_init_video(void);  // HDMI, LCD

// 파일. mode: 0=r 1=w 2=a 3=r+ 4=w+ 5=a+. 핸들 0~2는 표준 입출력.
long sys_fopen(int mode, const char* path);       // 핸들, 실패 -1
long sys_fclose(int handle);                       // 0, 실패 -1
long sys_fread(int handle, void* buf, long total); // 읽은 바이트 수, 실패 -1
long sys_fwrite(int handle, const void* buf, long total);
long sys_fseek(int handle, long offset, int whence);
long sys_ftell(int handle);

// 프로그램. 성공하면 반환하지 않는다.
long sys_execve(const char* path);
long sys_link_read(char* buf, long size, long cluster);  // 링크파일 내용, 읽은 바이트 수
__attribute__((noreturn)) void sys_exit(int status);    // nnix.os를 다시 실행

// 크래시 원인. kernel_crash가 다시 실행한 nnix.os에 넘기고, nnix가 메인 화면에 표시한다.
#define CRASH_NONE          0
#define CRASH_MEMORY_LAYOUT 1  // 로더가 넘긴 RAM 크기·rS가 배치 규약에 맞지 않음 (mem.c)

// 커널이 FPGA 하드웨어 폴트로 넘기는 에러 코드. 커널은 0x4000 | 값을 SysControl FAULT에 쓴다(mmix-fpga/pseudo/power/power.pseudo).
#define KERNEL_FAULT_NO_OS  1  // nnix.os를 찾지 못함

// 소프트웨어가 발견한 치명적 오류. 직전 실행이 크래시가 아니면 원인과 함께 nnix.os를 다시 실행하고,
// 연속 두 번째 크래시이면 FPGA에 꺼짐을 요청한다. nnix.os를 찾지 못하면 하드웨어 폴트로 멈춘다.
// 크래시 횟수와 원인은 로더가 $3, $4로 넘기고 crt0.s가 _crash_count, _crash_cause에 보존한다.
__attribute__((noreturn)) void kernel_crash(long cause);
extern long _crash_cause;  // 직전 실행의 크래시 원인 (CRASH_*)

// 장치
long sys_gettime(int* sec, int* usec);
long sys_video_present(int dev, const void* buf);  // dev: 0=기본 1=HDMI 2=LCD
long sys_audio_write(const int16_t* buf, long len);
long sys_input_joystick(int dev, joystick_t* out);
long sys_opl_write(unsigned int reg, unsigned int data);  // OPL3 레지스터 하나
// 음악(MIDI → OPL3). 먼저 GENMIDI lump를 넘기고, MIDI 단문 메시지(status | d1<<8 | d2<<16)를 하나씩 넘긴다.
long sys_midi_patches(const void* genmidi, long len);    // 0, 형식 오류 -1
long sys_midi_write(unsigned long msg);                  // 0, 악기 정의 전 -1

#endif
