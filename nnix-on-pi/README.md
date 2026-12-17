# nnix-on-pi

라즈베리 파이(aarch64 Linux)에서 nnix 메뉴와 앱을 VM 없이 네이티브로 돌린다. 앱은 파이용으로 빌드하고, 이 폴더는 앱이 쓰는 커널 API와 드라이버 함수만 제공한다.

## 동작

- 파이 전원 → nnix 메뉴(`nnix.os`) → 앱 → 앱이 끝나면(`sys_exit`, `kernel_crash`) 다시 nnix 메뉴.
- 메뉴와 앱은 각각 실행 파일이다. 앱 실행(`sys_execve`, 메뉴의 `kernel_exec_app`)은 프로세스를 그 실행 파일로 바꾸고(`exec`), 끝나면 SD 루트의 `nnix.os`로 바꾼다.
- 메뉴 타이틀은 `NNIX on PI`이고 글자색은 밝은 보라(`#B388FF`)다.
- 비프음(완료음·동작 중 비프)은 내지 않는다.
- P를 3초 누르면 파이를 다시 켠다(FPGA에서는 같은 누름에 꺼진다). 메뉴나 앱이 입력을 읽는 동안 동작한다.
- 메뉴와 앱은 자기 첫 화면이 나간 뒤부터 입력을 받는다. 그때 눌려 있던 버튼은 뗄 때까지 무시한다(앞 프로세스에서 누른 버튼이 새 누름으로 읽히지 않는다).
- 자동 시작 스크립트가 `nnix.os`를 반복 실행해, 앱이 비정상 종료해도 메뉴로 돌아온다.
- 화면은 640×480 HDMI 모드로 내고, 모니터는 FPGA 보드와 같은 Dell 1708FP다. 모니터 스펙은 `include/nnix_pi_monitor.h`가 정하며(`drivers/monitor-<이름>/spec.h` 포함), 파이 빌드의 C 소스에 모두 강제 포함된다. 메뉴와 앱은 FPGA에서 `-DMONITOR`를 줬을 때와 같은 레터박스(`nnix-os/kernel/device/letterbox.h`) 안에 그린다.
  - 8비트 화면(`sys_video_indexed_*`)의 변환은 앱이 `nnix_pi_video_letterbox()`(`include/nnix_pi_video.h`)로 알린 레터박스 안에 늘인다(둠).
  - 타이세이는 `pi/platform.c`가 `TAISEI_LETTERBOX`로 레터박스를 넘기고, 그 안을 4:3 화면으로 쓴다.

## SD 배치

- 앱은 SD의 두 번째 파티션(FAT32)에 둔다. PC에 SD를 꽂으면 드라이브로 보인다. 파이에서는 쓰기 가능하게 마운트한다.
- 이 파티션이 nnix의 SD 루트다(메뉴가 처음 뜬 디렉터리, 앱에는 환경 변수 `NNIX_ROOT`로 넘긴다). 배치 규약은 nnix와 같다(최상위 `README.md`): 게임은 `/2048.app/2048.app`처럼 SD 루트 바로 아래 게임 폴더에 둔다.
- 앱은 게임 폴더를 현재 디렉터리로 삼아 실행된다. `/`로 시작하는 경로는 SD 루트, 나머지는 게임 폴더 기준이다.
- 빌드 결과(빌드 폴더 기준)와 SD 자리는 다음과 같다. 게임 폴더에 있는 저장 파일과 설정은 그대로 두고 실행 파일만 바꾼다.

| 빌드 결과 | SD 자리 |
|---|---|
| `cmake/out/nnix.os` | `/nnix.os` |
| `cmake/out/<앱>.app`(2048, catjump, tetris, rogue, haikyu) | `/<앱>.app/<앱>.app` |
| `cmake/out/doom.engine` | `/doom/doom.engine` |
| `cdogs/sd/cdogs.app/` | `/cdogs.app/` |
| `taisei/sd/taisei.app/` | `/taisei.app/` |

- 라이선스 고지는 앱 빌드가 `cmake/apps/<앱>/`에 만든다(`2048.NOTICE`, `catjump.NOTICE`, `tetris.NOTICE`, 둠은 `NOTICE`). `cmake/out/`에는 모이지 않으므로 SD에 둘 때 게임 폴더에 함께 복사한다(둠은 `/doom/doom.NOTICE`). cdogs는 `COPYING`, 타이세이는 `COPYING.txt`가 SD 폴더에 함께 들어 있다.
- 타이세이는 빌드 폴더의 `taisei/sd/taisei.app/` 전체를 SD 루트에 둔다. `taisei.app` 실행 파일과 `data/` 리소스가 들어 있고 저장 데이터는 같은 폴더 아래 `save/`에 쓴다. SD에 두는 타이세이는 GLES 2.0(`TAISEI_RENDERER=gles20`) 빌드다.
- SD용 타이세이 실행 파일은 `aarch64-linux-gnu-strip`으로 심볼을 제거한다. 크래시 주소를 해석할 때는 같은 빌드의 `taisei/meson-<렌더러>/src/taisei`를 사용한다.

## 구성

| 경로 | 내용 |
|---|---|
| `runtime/` | 런타임 정적 라이브러리(Rust). `nnix-os/kernel/sys.h`의 `sys_*`, 드라이버 함수(`hdmi_present`, `usb_joystick` 등), 화면(DRM/KMS), 입력(evdev), 소리(ALSA, OPL3는 mmix-vm과 같은 Opal), 파일. MIDI는 `nnix-os/kernel/midi.c`를 그대로 링크한다 |
| `runtime/c/` | C로 둔 부분: FatFs 호환층(POSIX), 실행 흐름(`kernel_exec_app`, `sys_exit`, `kernel_crash`) |
| `include/` | 파이용 헤더. 빌드할 때 `nnix-os/kernel`보다 먼저 찾는다(`fatfs/ff.h` 등). 모니터 스펙 `nnix_pi_monitor.h`, 런타임 확장 함수 `nnix_pi_audio.h`(오디오 버퍼·출력 스레드 우선순위)와 `nnix_pi_video.h`(8비트 화면 레터박스) |

- C 라이브러리는 파이의 musl을 쓴다. nnix libc, MMIX 시작 코드(`crt0.s`, `crtn.s`), 링크 스크립트, 실행 파일 변환(`tools/mkexe.py`)은 쓰지 않는다.
- 앱의 MMIX 전용 파일 자리에는 앱 빌드가 대상에 맞는 파일을 고른다.
- 빌드는 x86_64 리눅스에서 zig(aarch64-linux-musl)와 cargo-zigbuild로 크로스 빌드한다. 처음 한 번 `nnix-on-pi/setup-tools.sh`로 Rust, zig, cargo-zigbuild, alsa-lib이 있는 Alpine sysroot를 사용자 홈에 설치한다. 소리 때문에 musl과 alsa-lib을 동적 링크한다(파이에 alsa-lib 필요).
- `nnix-on-pi/build.sh`의 기본 출력은 저장소의 `build/nnix-on-pi/`다. SD에 복사할 NNIX와 앱은 그 안의 `cmake/out/`에 생성된다.
- 타이세이 포크 소스가 있으면 `nnix-on-pi/build.sh`가 Meson 1.8 이상, Ninja, CMake, gettext와 Python의 Zstandard 지원(Python 3.13 이하에서는 `backports.zstd`)을 써서 `nnix` 렌더러로 빌드한다. `TAISEI_RENDERER=null`로 화면 출력 없이 크로스 빌드할 수 있다.
- 타이세이 GLES 2.0 빌드는 `TAISEI_RENDERER=gles20`으로 선택한다. 크로스 빌드 sysroot에는 `alsa-lib-dev`, `mesa-dev`, `libdrm-dev`와 해당 런타임 라이브러리가 필요하다.
- 파이에는 오디오용 `alsa-lib`와 GPU용 `mesa-gles mesa-egl mesa-gbm mesa-dri-gallium`을 설치한다. `mesa-dri-gallium`의 `vc4_dri.so`는 커널의 `vc4` DRM 장치를 사용한다.
- Alpine에서 `ntpd`를 OpenRC의 `default` 런레벨에 등록해 부팅 시 시계를 맞춘다. 디스크 없이 부팅하는 구성에서는 `apk cache download`로 패키지를 보존하고 `lbu commit`으로 설정을 저장한다.
