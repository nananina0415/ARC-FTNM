/* mmix-vm 보드 상수 (링커 스크립트 조각). BIOS ROM 링크(nnix-os/rom/rom.ld, NNIX_BOARD=vm)가 INCLUDE 한다.
 * PROVIDE라서 링크 시 --defsym MEM_SIZE=...가 이 값보다 우선한다. */
PROVIDE(MEM_SIZE = 0x10000000);

/* 실제 보드가 아니다. mmix-vm 빌드(mmix-vm/build.rs)는 VIRTUAL_BOARD가 0이 아닌 폴더를 흉내 낼 보드 후보에서 뺀다. */
PROVIDE(VIRTUAL_BOARD = 1);
