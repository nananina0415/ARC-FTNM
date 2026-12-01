/* mmix-vm 보드 상수 (링커 스크립트 조각). BIOS ROM 링크(nnix-os/rom/rom.ld, NNIX_BOARD=vm)가 INCLUDE 하고,
 * mmix-vm 빌드(mmix-vm/build.rs)가 같은 값을 읽어 게스트 RAM 크기로 쓴다.
 * PROVIDE라서 링크 시 --defsym MEM_SIZE=...가 이 값보다 우선한다. */
PROVIDE(MEM_SIZE = 0x10000000);
