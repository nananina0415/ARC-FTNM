! BIOS ROM 공용 상수. ROM의 각 .s 파일이 .include 한다.

! nnix 실행파일 헤더 (tools/mkexe.py). 값은 빅엔디언 octa.
EXE_HEADER_SIZE	IS	512
EXE_MAGIC	IS	0x00
EXE_HEADER	IS	0x08
EXE_FIX_END	IS	0x10
EXE_IMAGE	IS	0x18
EXE_REGS	IS	0x20

! 레지스터 영역 = UNSAVE 컨텍스트: 로컬 5 + hole 1 + 전역 (256-G) + 특수 12 + rG/rA 1 (octa)
! 길이 = (275 - G) * 8, G는 32~255. 로컬 수는 tools/mkexe.py APP_LOCALS와 같다.
APP_LOCALS	IS	5
REGS_BASE_OCTAS	IS	APP_LOCALS+1+256+12+1
REGS_MIN	IS	(REGS_BASE_OCTAS-255)*8
REGS_MAX	IS	(REGS_BASE_OCTAS-32)*8

! ROM 작업 영역: RAM 최상단 ROM_RAM_SIZE 바이트.
! 앱 로드가 끝날 때까지만 쓰고, 이후엔 앱이 이 영역을 덮어쓴다.
! LDO/STO의 즉시 오프셋은 8비트라서 변수는 0x00~0xFF에 둔다.
ROM_RAM_SIZE	IS	0x800
RAM_SDHC	IS	0x00
RAM_SPC	IS	0x08
RAM_FAT_LBA	IS	0x10
RAM_DATA_LBA	IS	0x18
RAM_ROOT_CLUS	IS	0x20
RAM_FAT_CACHED	IS	0x28
RAM_FILE_SIZE	IS	0x30
RAM_CRASH_CAUSE	IS	0x38
RAM_SIMIO	IS	0x40
RAM_SECBUF	IS	0x200
RAM_FATBUF	IS	0x400

! FAT32 클러스터 번호의 유효 범위: 2 이상, EOC(0x0FFFFFF8) 미만
FAT_EOC	IS	0x0FFFFFF8

! 시스템 제어 레지스터 (FPGA MMIO 블록 0xFFFD, 주소 0x0001_0000_0FFF_D000).
! boot(bit0)가 1이면 [0, 2^16)이 부트 ROM을 가리킨다. reset 뒤 1이고, ROM이 0으로 써서 RAM으로 돌린다.
! FAULT(0x08)에 에러 코드를 쓰면 FPGA가 폴트로 멈춘 상태가 되어 코드를 표시한다(mmix-fpga/pseudo/power/power.pseudo).
SYS_CONTROL_ML	IS	0x0FFF
SYS_CONTROL_L	IS	0xD000
SYS_FAULT	IS	0x08
SYS_BEEP	IS	0x18
! SYS_BEEP 값: [8] 동작 중 비프(약 3초마다 1번) 켜기, [0..3] n번 울리기 (mmix-fpga/pseudo/boot/boot.pseudo)
BEEP_HEARTBEAT	IS	0x100
FAULT_BIOS	IS	0x3000

! 실패 시 $255에 넣고, FAULT_BIOS와 합쳐 SYS_FAULT에 쓴 뒤 멈추는 오류 코드
ERR_SD	IS	1
ERR_MOUNT	IS	2
ERR_NO_OS	IS	3
ERR_NO_EXE	IS	4
ERR_READ	IS	5
ERR_IMAGE	IS	6
ERR_MEM	IS	7
