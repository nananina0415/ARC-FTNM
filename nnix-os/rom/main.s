! BIOS ROM 진입점. ROM 시작 주소(MMIO 블록 0, 2^48)에 놓인다.
!
! 두 경로로 들어온다.
!   리셋: $255 < 2. 루트 디렉토리의 NNIX.OS를 올린다. CPU는 리셋 뒤 범용 레지스터를 모두 0으로 지우므로 $255는 0이다.
!     FPGA는 리셋 뒤 [0, 2^16)을 부트 ROM에 겹쳐 두므로 0번지(ROM 오프셋 0)에서 들어온다.
!     먼저 2^48 쪽 주소로 옮겨 간 뒤 겹침을 끈다(rom.inc SYS_CONTROL).
!   execve: proc_execve가 GO로 ROM 시작 주소에 들어온다.
!     $255 = 실행파일 (상위 32비트: 파일 크기 또는 0, 하위 32비트: 시작 클러스터)
!     $254 = 실행 위치 (상위 32비트: 게임 디렉토리 클러스터, 하위 32비트: 링크파일 클러스터)
!     $253 = 연속 크래시 횟수, $252 = 크래시 원인
!     FAT32 클러스터 번호는 2부터라서 $255 값으로 두 경로를 구분한다.
! 두 경로 모두 SD 초기화와 FAT32 마운트를 거쳐 loader.s의 load_and_run으로 간다.
! 실패하면 $255에 오류 코드(rom.inc ERR_*)를 넣고, FAULT_BIOS와 합친 값을 SysControl FAULT에 쓴 뒤
! TRAP 0,0,0으로 멈춘다. FPGA는 폴트로 멈춘 상태가 되어 에러 코드를 표시한다.

	.include "rom.inc"

	.section .text.rom.entry,"ax"
	.global	rom_entry
	.global	rom_ram
	.global	rom_mem_size

rom_entry	IS	@
	! GETA는 PC 기준이라 겹침에서 들어오면 ROM 오프셋을, 2^48 쪽에서 들어오면 그 주소를 준다.
	! bit 48을 켜면 두 경우 모두 2^48 쪽 주소가 된다. $0은 아래에서 다시 쓴다.
	GETA	$0,rom_high
	ORH	$0,1
	GO	$0,$0,0
	! proc.c가 폴더 앱 실행 규약을 지원하는 ROM인지 확인한다.
	.p2align 3
	.ascii	"NNIXDIR1"
rom_high	IS	@
	! [0, 2^16)을 RAM으로 돌린다(boot = 0). execve로 들어왔으면 이미 0이다.
	SETH	$0,1
	ORML	$0,SYS_CONTROL_ML
	ORL	$0,SYS_CONTROL_L
	STCO	0,$0,0
	! 적재하는 동안 동작 중 비프(약 3초마다 1번)를 켠다. 커널이 nnix 메뉴 준비나 앱의 첫 화면에서 끈다.
	SETL	$1,BEEP_HEARTBEAT
	STOU	$1,$0,SYS_BEEP
	! 전달값을 로컬로 옮기고 나머지 로컬을 버린다(PUT rL은 줄이기만 한다).
	SET	$0,$255
	SET	$1,$254
	SET	$2,$253
	SET	$3,$252
	PUT	rL,4
	! $0 실행파일 정보, $1 실행 위치, $2 크래시 횟수, $3 크래시 원인, $4 호출 위치
	PUSHJ	$4,sd_init
	BNZ	$4,fail_sd
	PUSHJ	$4,fat_mount
	BNZ	$4,fail_mount
	CMPU	$4,$0,2
	BNN	$4,run
	PUSHJ	$4,boot_find_os
	BZ	$4,fail_no_os
	SET	$0,$4
	SET	$1,0
	SET	$2,0
	SET	$3,0
run	IS	@
	SET	$5,$0
	SET	$6,$1
	SET	$7,$2
	SET	$8,$3
	PUSHJ	$4,load_and_run
	! load_and_run은 성공하면 돌아오지 않고, 실패하면 오류 코드를 돌려준다.
	SET	$255,$4
	JMP	halt
fail_sd	IS	@
	SET	$255,ERR_SD
	JMP	halt
fail_mount	IS	@
	SET	$255,ERR_MOUNT
	JMP	halt
fail_no_os	IS	@
	SET	$255,ERR_NO_OS
halt	IS	@
	SETH	$0,1
	ORML	$0,SYS_CONTROL_ML
	ORL	$0,SYS_CONTROL_L
	SETL	$1,FAULT_BIOS
	OR	$1,$1,$255
	STOU	$1,$0,SYS_FAULT
halt_stop	IS	@
	TRAP	0,0,0
	JMP	halt_stop

! $0 ← ROM 작업 영역 시작 주소 (mem_size - ROM_RAM_SIZE)
rom_ram	IS	@
	GETA	$0,rom_mem_size
	LDOU	$0,$0,0
	SETL	$1,ROM_RAM_SIZE
	SUBU	$0,$0,$1
	POP	1,0

! RAM 크기. MEM_SIZE는 보드 드라이버의 board.ld가 정한다(rom.ld가 INCLUDE).
	.p2align 3
rom_mem_size	IS	@
	.8byte	MEM_SIZE
