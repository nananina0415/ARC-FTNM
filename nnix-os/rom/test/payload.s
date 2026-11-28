! ROM 테스트용 실행파일. nnix-os/link.ld로 ELF 링크하고 tools/mkexe.py로 변환해 디스크 이미지에 넣는다.
! ROM이 넘긴 상태를 한 줄로 출력하고 멈춘다(16진수, 공백 구분).
!   ID $0 $1 $2 $3 $4 rL rS rO rG _fix_end 데이터합 $253 $254
! $253/$254는 GREG로 잡은 전역 레지스터라 실행파일의 레지스터 영역에서 초기값이 온다.
! 어셈블할 때 --defsym PAYLOAD_ID=...를 주고, 데이터 블록은 data.bin(.incbin)이다.

	.global	_start

	.section .text.crt0,"ax"
_start	IS	@
	! UNSAVE 직후 값을 다른 레지스터를 쓰기 전에 읽는다.
	! $5에 쓰면 그 명령에서 이미 L이 6이 되므로 rL은 전역 $255로 받는다.
	GET	$255,rL
	SET	$5,$255
	GET	$6,rS
	GET	$7,rO
	GET	$8,rG
	! 데이터 블록 바이트 합
	GETA	$9,data_block
	GETA	$10,data_end
	SET	$11,0
sum_loop	IS	@
	CMPU	$12,$9,$10
	BNN	$12,sum_done
	LDBU	$12,$9,0
	ADDU	$11,$11,$12
	ADDU	$9,$9,1
	JMP	sum_loop
sum_done	IS	@
	GETA	$20,line
	SET	$22,$20
	SET	$23,PAYLOAD_ID
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$0
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$1
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$2
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$3
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$4
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$5
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$6
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$7
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$8
	PUSHJ	$21,hex
	SET	$22,$21
	GETA	$23,_fix_end
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$11
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$253
	PUSHJ	$21,hex
	SET	$22,$21
	SET	$23,$254
	PUSHJ	$21,hex
	SET	$12,10
	STBU	$12,$21,0
	SET	$12,0
	STBU	$12,$21,1
	SET	$255,$20
	TRAP	0,7,1
	SET	$255,0
	TRAP	0,0,0

! $0 쓸 위치, $1 값 → 16자리 16진수와 공백을 쓰고 $0 ← 다음 위치
hex	IS	@
	SET	$2,60
hex_loop	IS	@
	SRU	$3,$1,$2
	AND	$3,$3,15
	CMP	$4,$3,10
	BN	$4,hex_digit
	ADD	$3,$3,39
hex_digit	IS	@
	ADD	$3,$3,48
	STBU	$3,$0,0
	ADD	$0,$0,1
	SUB	$2,$2,4
	BNN	$2,hex_loop
	SET	$3,32
	STBU	$3,$0,0
	ADD	$0,$0,1
	POP	1,0

! 전역 레지스터: 링커가 $254, $253 순서로 배정한다(G = 253).
glob_const	GREG	0x0123456789ABCDEF
glob_addr	GREG	data_block

	.section .data
data_block	IS	@
	.incbin	"data.bin"
data_end	IS	@

	.section .bss
	.p2align 3
line	IS	@
	.skip	256
	.skip	4000
