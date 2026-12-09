# Rogue 포트

ARC-FTNM 저장소 루트에서 실행합니다.

| 대상 | 명령 |
| --- | --- |
| 데스크톱 포트 | `python apps/rogue/run.py --debug` |
| NNIX 포트 | `python apps/rogue/run.py --target mmix` |
| 모던로그 데스크톱판 | `python apps/rogue/modern-rogue-kr/run.py --debug` |

데스크톱 포트에서는 방향키로 스틱을 조작하고 `A`, `B`, `C`, `D`, `W`, `X`, `Y` 키로 보드 버튼을 대신합니다. `--debug`를 붙이면 `G`로 격자를 전환하고 `F1`으로 타일 확인방을 열 수 있습니다. NNIX에서는 빌드된 `rogue.app`을 SD 카드의 `/rogue.app/`에 복사해 실행합니다. 저장 슬롯과 점수도 게임 폴더에 둡니다. 실행 도구가 있으면 `--runner`로 전달할 수 있습니다.

포트 빌드는 [prepare_source.py](port/prepare_source.py)로 모던로그 소스를 빌드 디렉터리에 복사하고 [rogue.patch](port/rogue.patch)를 적용합니다. 데스크톱 포트는 SDL과 키보드 매핑을, NNIX 포트는 [mmix/](mmix/)의 HDMI·조이스틱·파일 처리를 사용합니다. NNIX 포트는 화면을 모니터 레터박스(`nnix-os/kernel/device/letterbox.h`) 안에 그립니다. FPGA는 `-DMONITOR`로 정한 모니터, 파이는 `nnix-on-pi/include/nnix_pi_monitor.h`의 모니터 스펙을 씁니다. 모던로그는 [자체 실행 안내](modern-rogue-kr/README.md)를 따릅니다.
