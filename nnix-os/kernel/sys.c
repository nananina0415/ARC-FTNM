#include "sys.h"
#include "fs.h"
#include "proc.h"
#include "device/types.h"
#include "device/timer.h"
#include "device/opl.h"
#include "midi.h"
#include "device/hdmi.h"
#include "device/frame.h"
#include "device/render.h"
#include "device/lcd.h"
#include "device/audio.h"
#include "device/usb.h"
#include "fatfs/ff.h"
#include <string.h>

// ── 초기화 ────────────────────────────────────────────────────────

static FATFS _fs;
static int   _fs_ready    = 0;
static int   _video_ready = 0;

void kernel_init_fs(void) {
    if (_fs_ready) return;
    _fs_ready = 1;
    f_mount(&_fs, "", 1);
}

void kernel_init_video(void) {
    if (_video_ready) return;
    _video_ready = 1;
    hdmi_init();
    lcd_init();
}

// UART 출력 (DEV_UART MMIO 레지스터 직접 접근)
static void _uart_write(const char* buf, long len) {
    const mmio_entry_t* e = mmio_find(DEV_UART);
    if (!e) return;
    volatile long* tx = (volatile long*)mmio_base(e->block);
    for (long i = 0; i < len; i++)
        tx[0] = (long)(unsigned char)buf[i];
}

// ── 파일 ──────────────────────────────────────────────────────────

long sys_fopen(int mode, const char* path) {
    kernel_init_fs();
    int h;
    for (h = FD_STDERR + 1; h < MAX_FILES; h++)
        if (!file_table[h].used) break;
    if (h == MAX_FILES) return -1;
    static const char* const modes[] = {"r", "w", "a", "r+", "w+", "a+"};
    if (mode < 0 || mode > 5) return -1;
    return file_open(h, path, modes[mode]) == 0 ? h : -1;
}

long sys_fclose(int handle) {
    return file_close(handle);
}

long sys_fread(int handle, void* buf, long total) {
    return file_read(handle, buf, 1, total);
}

long sys_fwrite(int handle, const void* buf, long total) {
    if (handle == FD_STDOUT || handle == FD_STDERR) {
        _uart_write((const char*)buf, total);
        return total;
    }
    return file_write(handle, buf, 1, total);
}

long sys_fseek(int handle, long offset, int whence) {
    return file_seek(handle, offset, whence);
}

long sys_ftell(int handle) {
    return file_tell(handle);
}

long sys_file_replace_async(const char* path, const void* buffer, long size) {
    kernel_init_fs();
    return file_job_start(path, buffer, size);
}

long sys_file_job_poll(long job) {
    return file_job_poll(job);
}

long sys_file_job_wait(long job) {
    return file_job_wait(job);
}

// ── 프로그램 ──────────────────────────────────────────────────────

static long exec_file(const char* path, uint32_t link_cluster, uint32_t directory_cluster,
                      long crash_count, long crash_cause) {
    kernel_init_fs();
    FIL fil;
    if (f_open(&fil, path, FA_READ) != FR_OK) return -1;
    uint32_t exe_cluster = fil.obj.sclust;
    uint32_t size = f_size(&fil);
    f_close(&fil);
    if (size == 0) return -1;
    const char* name = path[0] == '0' && path[1] == ':' ? path + 2 : path;
    int absolute = *name == '/' || *name == '\\';
    if (absolute) ++name;
    int in_root = (absolute || !_fs.cdir) && !strchr(name, '/') && !strchr(name, '\\');
    return proc_execve(exe_cluster, in_root ? 0 : size, link_cluster, directory_cluster, crash_count, crash_cause);
}

long sys_execve(const char* path) {
    return exec_file(path, 0, _fs.cdir, 0, CRASH_NONE);
}

long kernel_exec_app(const char* path, uint32_t link_cluster, uint32_t directory_cluster) {
    return exec_file(path, link_cluster, directory_cluster, 0, CRASH_NONE);
}

void kernel_set_app_dir(uint32_t directory_cluster) {
    if (!directory_cluster) return;
    kernel_init_fs();
    // FAT32의 작업 디렉토리는 메뉴가 열어 확인한 디렉토리의 시작 클러스터로 넘긴다.
    if (_fs.fs_type == FS_FAT32 && directory_cluster >= 2 && directory_cluster < _fs.n_fatent)
        _fs.cdir = directory_cluster;
}

// 링크파일은 실행 항목이 있던 디렉토리에서 시작 클러스터로 찾는다.
long sys_link_read(char* buf, long size, long cluster) {
    kernel_init_fs();
    DIR dir;
    FILINFO fi;
    if (f_opendir(&dir, "") != FR_OK) return -1;
    FIL fil;
    int found = 0;
    while (f_readdir(&dir, &fi) == FR_OK && fi.fname[0] != '\0') {
        if (fi.fattrib & AM_DIR) continue;
        if (f_open(&fil, fi.fname, FA_READ) != FR_OK) continue;
        long cl = (long)fil.obj.sclust;
        if (cl == cluster) { found = 1; break; }
        f_close(&fil);
    }
    f_closedir(&dir);
    if (!found) return -1;
    UINT br = 0;
    FRESULT result = f_read(&fil, (void*)buf, (UINT)size, &br);
    f_close(&fil);
    return result == FR_OK ? (long)br : -1;
}

// 시스템 제어 레지스터 (DEV_SYS, mmix-fpga/pseudo/boot/boot.pseudo SysControl)
#define SYS_FAULT        1       // octa 1 = 0x08: 쓰면 그 에러 코드로 폴트에 들어간다
#define SYS_OFF          2       // octa 2 = 0x10: 쓰면 꺼짐으로 간다
#define SYS_BEEP         3       // octa 3 = 0x18: [8] 동작 중 비프, [0..3] n번 울리기
#define BEEP_HEARTBEAT   0x100
#define FAULT_KERNEL     0x4000

static volatile unsigned long* _sys_control(void) {
    const mmio_entry_t* e = mmio_find(DEV_SYS);
    return e ? (volatile unsigned long*)mmio_base(e->block) : 0;
}

void sys_beep(int count, int heartbeat) {
    volatile unsigned long* sys = _sys_control();
    if (sys) sys[SYS_BEEP] = (heartbeat ? BEEP_HEARTBEAT : 0) | ((unsigned long)count & 7);
}

// CPU 정지(HALT). 폴트·꺼짐 요청 뒤에 FPGA가 처리할 때까지, 또는 시스템 제어가 없는 보드에서 멈춘다.
__attribute__((noreturn)) static void _stop(void) {
    for (;;) __asm__ volatile ("TRAP 0,0,0");
}

// 하드웨어 폴트: 에러 코드를 FPGA에 넘기고 멈춘다. FPGA가 에러 코드 표시와 비프음을 낸다.
__attribute__((noreturn)) static void _fault(unsigned long code) {
    volatile unsigned long* sys = _sys_control();
    if (sys) sys[SYS_FAULT] = FAULT_KERNEL | code;
    _stop();
}

// 꺼짐: P 버튼 3초 누름과 같은 꺼짐 상태로 간다.
__attribute__((noreturn)) static void _power_off(void) {
    volatile unsigned long* sys = _sys_control();
    if (sys) sys[SYS_OFF] = 1;
    _stop();
}

// 앱이 끝나면 OS를 다시 올린다. nnix.os를 찾지 못하면 폴트로 멈춘다.
void sys_exit(int status) {
    (void)status;
    exec_file("/nnix.os", 0, 0, 0, CRASH_NONE);
    _fault(KERNEL_FAULT_NO_OS);
}

extern long _crash_count;  // crt0.s: 로더가 넘긴 연속 크래시 횟수

void kernel_crash(long cause) {
    if (_crash_count >= 1) _power_off();
    exec_file("/nnix.os", 0, 0, _crash_count + 1, cause);
    _fault(KERNEL_FAULT_NO_OS);
}

// ── 장치 ──────────────────────────────────────────────────────────

long sys_gettime(int* sec, int* usec) {
    timer_get(sec, usec);
    return 0;
}

/* dev: 0=기본, 1=HDMI, 2=LCD
 * 기본은 HDMI → LCD 순서로 시도. 드라이버가 -1 반환 시 다음 대안으로 넘어감. */
// 앱이 첫 화면을 내면 적재가 끝난 것이므로 BIOS가 켠 동작 중 비프를 끈다.
static void video_started(void) {
    static int _started = 0;
    if (!_started) {
        _started = 1;
        sys_beep(0, 0);
    }
}

// HDMI 프레임버퍼는 HDMI_FRAME_ALIGN 바이트 정렬이어야 한다. 아니면 내보내지 않고 -1을 돌려준다.
static int hdmi_present_aligned(const void* buf) {
    if ((uintptr_t)buf & (HDMI_FRAME_ALIGN - 1)) return -1;
    return hdmi_present((const uint8_t*)buf, HDMI_WIDTH, HDMI_HEIGHT);
}

long sys_video_present(int dev, const void* buf) {
    kernel_init_video();
    video_started();
    int r;
    switch (dev) {
    case 0:
        r = hdmi_present_aligned(buf);
        if (r == 0) return 0;
        return (long)lcd_present((const uint8_t*)buf, LCD_WIDTH, LCD_HEIGHT);
    case 1: return (long)hdmi_present_aligned(buf);
    case 2: return (long)lcd_present((const uint8_t*)buf, LCD_WIDTH, LCD_HEIGHT);
    default: return -1;
    }
}

long sys_video_indexed_open(void** screen, void** mask) {
    kernel_init_video();
    if (frame_init() != 0) return -1;
    *screen = frame_screen();
    *mask   = frame_mask();
    return 0;
}

long sys_video_indexed_target(void** rgb) {
    *rgb = frame_target();
    return 0;
}

long sys_video_indexed_present(const void* palette) {
    video_started();
    frame_present((const uint8_t*)palette);
    return 0;
}

long sys_render_open(void** regs) {
    render_regs_t* r = render_init();
    if (!r) return -1;
    *regs = (void*)r;
    return 0;
}

long sys_audio_write(const int16_t* buf, long len) {
    return (long)audio_write(buf, (int)len);
}

long sys_input_joystick(int dev, joystick_t* out) {
    switch (dev) {
    case 0:
    case 1: return (long)usb_joystick(out);
    default: return -1;
    }
}

long sys_opl_write(unsigned int reg, unsigned int data) {
    return (long)opl_write(reg, data);
}

long sys_midi_patches(const void* genmidi, long len) {
    return (long)midi_set_patches(genmidi, len);
}

long sys_midi_write(unsigned long msg) {
    return (long)midi_write(msg);
}
