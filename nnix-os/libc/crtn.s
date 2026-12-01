! GCC MMIX(mmixware ABI)가 쓰는 전역 레지스터를 예약한다. GCC libgcc/config/mmix/crtn.S와 같은 순서다.
! 링커 스크립트(nnix-os/link.ld 등)가 이 파일의 .MMIX.reg_contents를 맨 위에 두므로 아래 레지스터는
! $254부터 차례로 잡히고, 링커가 배정하는 주소 기준 레지스터는 $246부터 아래로 내려간다.
!   $254 스택 포인터, $253 프레임 포인터, $252 static chain, $251 구조체 반환 주소, $250~$247 예외 반환 상태
! $255는 GCC와 로더가 임시로 쓰므로 배정 대상이 아니다.

sp	GREG
fp	GREG
static_chain	GREG
struct_value_reg	GREG
eh_state_3	GREG
eh_state_2	GREG
eh_state_1	GREG
eh_state_0	GREG
