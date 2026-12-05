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

// 파일 교체 작업의 완료를 기다리지 않고 0 이상의 작업 번호를 반환한다. 접수 실패는 -1이다.
// 호출자는 wait가 반환할 때까지 경로와 버퍼를 유효하게 유지하고 내용을 변경하지 않는다.
// size는 바이트 수다. 성공 시 임시 파일 쓰기와 닫기, 대상 파일 교체까지 끝난다.
// 실패 시 교체 전 대상 파일은 보존한다.
long sys_file_replace_async(const char *path, const void *buffer, long size);
// 작업은 poll과 wait를 부를 때마다 한 단계(열기, 4 KB 쓰기, 닫기, 교체 중 하나)씩 진행한다. 프레임마다 poll하면 저장이 여러 프레임에 나뉜다.
// 진행 중은 0, 성공은 1, 실패 또는 유효하지 않은 작업 번호는 -1이다. 작업 번호는 유지한다.
long sys_file_job_poll(long job);
// 완료까지 기다린 뒤 작업 번호를 해제한다. 성공은 0, 실패 또는 잘못된 작업 번호는 -1이다.
long sys_file_job_wait(long job);

// 프로그램. 성공하면 반환하지 않는다.
long sys_execve(const char* path);
long kernel_exec_app(const char* path, uint32_t link_cluster, uint32_t directory_cluster);
void kernel_set_app_dir(uint32_t directory_cluster);
long sys_link_read(char* buf, long size, long cluster);  // 작업 디렉토리의 링크파일, 읽은 바이트 수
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
long sys_video_present(int dev, const void* buf);  // dev: 0=기본 1=HDMI 2=LCD. 첫 호출에서 동작 중 비프를 끈다. HDMI 버퍼는 HDMI_FRAME_ALIGN 정렬이어야 하고 아니면 -1
// 8비트 화면 출력(프레임 변환기, device/frame.h). 장치가 없으면 -1이고, 앱은 RGB 화면을 sys_video_present로 낸다.
// open: 원본 창(FRAME_SCREEN_WIDTH × FRAME_SCREEN_HEIGHT, 앱이 화면으로 그린다)과 글자 마스크 창 주소
// target: 변환기가 다음 프레임을 받을 수 있을 때까지 기다리고 다음 출력 버퍼(HDMI RGB). 글자는 여기에 그리고 마스크 창에 표시한다
// present: 팔레트(256 × RGB)를 넘기고 변환을 시작한다. 원본 창 복사가 끝나면 돌아온다. 첫 호출에서 동작 중 비프를 끈다
long sys_video_indexed_open(void** screen, void** mask);
long sys_video_indexed_target(void** rgb);
long sys_video_indexed_present(const void* palette);
// 렌더 가속기(device/render.h). 원본 창에 그리는 명령 레지스터 주소를 *regs에 넣는다. 장치가 없으면 -1
long sys_render_open(void** regs);
// 비프음(FPGA 시스템 제어 BEEP). count가 0이 아니면 그 횟수만큼 울리고, heartbeat는 동작 중 비프(약 3초마다 1번)를 켜거나 끈다.
// 1번은 동작 중, 2번은 성공적으로 완료, 3번은 에러(FPGA 폴트가 직접 낸다)로 쓴다.
void sys_beep(int count, int heartbeat);
long sys_audio_write(const int16_t* buf, long len);
long sys_input_joystick(int dev, joystick_t* out);
long sys_opl_write(unsigned int reg, unsigned int data);  // OPL3 레지스터 하나
// 음악(MIDI → OPL3). 먼저 GENMIDI lump를 넘기고, MIDI 단문 메시지(status | d1<<8 | d2<<16)를 하나씩 넘긴다.
long sys_midi_patches(const void* genmidi, long len);    // 0, 형식 오류 -1
long sys_midi_write(unsigned long msg);                  // 0, 악기 정의 전 -1

#endif
