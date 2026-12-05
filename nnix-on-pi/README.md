# nnix-on-pi

라즈베리 파이(aarch64 Linux)에서 nnix 메뉴와 앱을 VM 없이 네이티브로 돌린다. 앱은 파이용으로 빌드하고, 이 폴더는 앱이 쓰는 커널 API와 드라이버 함수만 제공한다.

## 동작

- 파이 전원 → nnix 메뉴(`nnix.os`) → 앱 → 앱이 끝나면(`sys_exit`, `kernel_crash`) 다시 nnix 메뉴.
- 메뉴와 앱은 각각 실행 파일이다. 앱 실행(`sys_execve`, 메뉴의 `proc_execve`)은 프로세스를 그 실행 파일로 바꾸고(`exec`), 끝나면 `nnix.os`로 바꾼다.
- 자동 시작 스크립트가 `nnix.os`를 반복 실행해, 앱이 비정상 종료해도 메뉴로 돌아온다.

## SD 배치

- 앱은 SD의 두 번째 파티션(FAT32)에 둔다. PC에 SD를 꽂으면 드라이브로 보인다. 파이에서는 쓰기 가능하게 마운트한다.
- 앱 폴더가 nnix의 SD 루트다. `/파일`과 상대 경로는 모두 이 폴더 기준이다.
- 메뉴는 앱 폴더의 `이름.app`과 `이름.link.app`(첫 단어가 실행 파일, 나머지가 인자)을 보여 준다.

## 구성

| 경로 | 내용 |
|---|---|
| `runtime/` | 런타임 정적 라이브러리(Rust). `nnix-os/kernel/sys.h`의 `sys_*`, 드라이버 함수(`hdmi_present`, `usb_joystick` 등), 화면(DRM/KMS), 입력(evdev), 소리(ALSA, OPL3는 mmix-vm과 같은 Opal), 파일. MIDI는 `nnix-os/kernel/midi.c`를 그대로 링크한다 |
| `runtime/c/` | C로 둔 부분: FatFs 호환층(POSIX), 실행 흐름(`proc_execve`, `sys_exit`, `kernel_crash`) |
| `include/` | 파이용 헤더. 빌드할 때 `nnix-os/kernel`보다 먼저 찾는다(`fatfs/ff.h` 등) |

- C 라이브러리는 파이의 musl을 쓴다. nnix libc, MMIX 시작 코드(`crt0.s`, `crtn.s`), 링크 스크립트, 실행 파일 변환(`tools/mkexe.py`)은 쓰지 않는다.
- 앱의 MMIX 전용 파일 자리에는 앱 빌드가 대상에 맞는 파일을 고른다.
- 빌드는 원격 빌드 서버에서 zig(aarch64-linux-musl)와 cargo-zigbuild로 크로스 빌드한다. 소리 때문에 musl과 alsa-lib을 동적 링크한다(파이에 alsa-lib 필요).
