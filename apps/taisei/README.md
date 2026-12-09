# 타이세이 포트

[Taisei Project](https://taisei-project.org/)를 NNIX on PI(라즈베리 파이)와 Windows에서 실행하는 포트입니다. 게임 소스는 포크 [taisei-kr](https://github.com/nananina0415/taisei-kr)(`taisei-kr/`, 별도 저장소)이고, 이 폴더에는 실행·빌드 스크립트와 파이 플랫폼 코드가 있습니다.

| 경로 | 내용 |
| --- | --- |
| `run.py` | Windows판 빌드와 실행 |
| `build_pi.py` | 파이용 빌드와 SD 폴더 모으기(`nnix-on-pi/build.sh`가 부른다) |
| `pi/platform.c` | 파이 실행 파일의 시작 코드: 환경 변수, 조작 배치, 크래시 보고, 메뉴로 돌아가기 |
| `pi/aarch64-meson.ini`, `pi/zigcxx` | 파이 크로스 빌드 설정과 zig C++ 컴파일러 |
| `compare_frames.py`, `compare_gallery.py`, `summarize_compare.py` | 렌더러 프레임 비교 도구 |

## Windows

ARC-FTNM 저장소 루트에서 실행합니다. MSYS2 UCRT64의 gcc·g++·ninja가 필요하고, Meson은 빌드 폴더에 받습니다.

```powershell
python apps/taisei/run.py
```

OpenGL(gl33) 렌더러와 SDL 오디오로 빌드하며 결과는 `build/taisei-desktop/`입니다. `--build-only`는 실행 파일과 번역 파일만 빌드하고, `--lang`으로 언어(`ko`, `en`, `de`, `fr_CA`, `zh_CN`, 기본 `ko`)를 고릅니다.

## 라즈베리 파이(NNIX on PI)

`nnix-on-pi/build.sh`가 런타임을 빌드한 뒤 `build_pi.py`로 타이세이를 빌드합니다. 파이에서는 GLES 2.0 렌더러를 쓰므로 `TAISEI_RENDERER=gles20`으로 빌드합니다(필요한 sysroot는 [nnix-on-pi/README.md](../../nnix-on-pi/README.md)).

결과는 빌드 폴더의 `taisei/sd/taisei.app/`입니다. 심볼을 뺀 실행 파일 `taisei.app`, 리소스 `data/`, `COPYING.txt`가 들어 있으며 이 폴더 전체를 SD 루트의 `/taisei.app/`에 둡니다. 설정·진행·리플레이는 같은 폴더의 `save/`에 저장합니다. 크래시 주소는 같은 빌드의 `taisei/meson-gles20/src/taisei`(심볼 포함)로 해석합니다.

`pi/platform.c`는 다음을 정해 게임을 시작합니다.

- 화면은 KMSDRM, 소리는 ALSA, 언어는 한국어(`ko_KR`)입니다. 리소스는 `data`, 저장은 `save`, 캐시는 `save/cache`입니다.
- 전체 화면을 설정의 해상도(640×480)에 가장 가까운 HDMI 모드로 띄웁니다(`TAISEI_FULLSCREEN_EXCLUSIVE`).
- 파이 모니터 스펙(`nnix-on-pi/include/nnix_pi_monitor.h`)의 레터박스를 `TAISEI_LETTERBOX`로 넘겨, 그 안을 4:3 화면으로 씁니다.
- 스테이지 화면 맨 아래 왼쪽에 조작 안내를 보입니다(`TAISEI_CONTROLS_HINT`).
- 5초마다 구간별 시간을 `save/log.txt`에 남깁니다(`TAISEI_FRAME_STATS`).
- 게임이 끝나면 NNIX 메뉴(`nnix.os`)로 돌아갑니다.

포크가 추가한 환경 변수는 `taisei-kr/doc/ENVIRON.rst`의 "taisei-kr (NNIX on PI)" 절에 있습니다.

### 조작

패널의 큰 버튼은 아랫줄 A B C D, 윗줄 W X Y Z입니다.

| 동작 | 입력 |
| --- | --- |
| 이동 | 스틱 |
| 사격 | A |
| 스페셜·메뉴 취소·대화 넘기기 | B |
| 폭탄 | W, X |
| 저속 이동 | C, D |
| 일시정지 | P |

## 포크의 변경

- 렌더러: nnix 소프트웨어 렌더러와 GLES 2.0(vc4) 렌더러를 더했습니다.
- 한국어 번역을 넣었습니다.
- 에셋: 640×480 화면에 맞춰 아틀라스를 원본의 0.4배(최대 2048)로, 3D 배경 등 그 밖의 텍스처를 긴 변 512 이하로 줄였습니다.
- 스테이지 준비: 시작 전에 리소스를 모두 불러오고 화면 밖에서 한 번씩 그린 뒤, 틱 간격이 1초 동안 안정되면 시작합니다(최대 10초).
- 폭탄·피격 중에는 4틱에 한 번 그리고, 늦어진 로직 틱을 한 바퀴에 4틱까지 몰아서 돌립니다.
- 3스테이지는 환경 반사를 쓰지 않고, 숲 배경을 렌더 두 번에 한 번 새로 그립니다.
- 타이틀 자동 데모는 1스테이지부터 틀고, 빨리 감기가 끝난 뒤 10초만 보여 줍니다. 빨리 감기 중에는 로딩 문구만 그립니다.
- 옵션: 내 탄·아이템 투명도(기본 0.5), 스페셜 키로 메뉴 취소, 음량 게이지를 제곱한 음량 곡선.

## 렌더러 비교

`TAISEI_CAPTURE_FRAMES`로 렌더러마다 같은 리플레이의 같은 프레임을 저장한 뒤 비교합니다.

- `compare_frames.py <기준 폴더> <새 결과 폴더> <출력 폴더>`: 같은 이름의 PNG끼리 PSNR·SSIM·화소 차이를 계산하고 기준·새 결과·차이 이미지와 `report.csv`·`report.md`를 만듭니다.
- `summarize_compare.py <비교 폴더>`: 스테이지별 결과를 `summary.md`로 모읍니다.
- `compare_gallery.py <비교 폴더>`: 프레임별 이미지와 수치를 나란히 보이는 `index.html`을 만듭니다.

## 라이선스

타이세이는 MIT 라이선스이고, 음악은 Tuck V의 CC-BY 4.0입니다(`taisei-kr/COPYING.txt`). SD 폴더에는 `COPYING.txt`를 함께 둡니다.
