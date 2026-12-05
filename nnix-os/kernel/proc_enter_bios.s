	.global proc_enter_bios
	.text

! mmixware 호출 인자: $0 실행파일 크기·클러스터, $1 게임 디렉토리·링크파일 클러스터,
! $2 크래시 횟수, $3 크래시 원인, $4 BIOS 주소.
! BIOS 전달값을 쓰면 C의 스택 포인터($254)와 프레임 포인터($253)를 잃는다.
! 모든 입력은 로컬 레지스터에 있으므로 스택을 읽지 않고 BIOS로 넘어간다.
proc_enter_bios IS @
	PUT	rG,252
	SET	$255,$0
	SET	$254,$1
	SET	$253,$2
	SET	$252,$3
	GO	$0,$4,0
