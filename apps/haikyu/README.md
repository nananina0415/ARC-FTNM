# 하이큐 배구 NNIX 포트

[원본 하이큐 배구](https://github.com/alexlim2002/Haikyuvolleyball)의 1대1 배구를 ARC-FTNM용 C 앱으로 이식한다. [브라우저 API 헤더](port/browser_api.h)는 게임에 필요한 Canvas 2D, 입력 이벤트, 프레임 예약, 에셋 로딩, 오디오, 설정 저장 호출을 선언한다. [asset/](asset/)은 원본 커밋 `e6cae4f`의 경로와 파일 형식을 유지한다.

[C 엔진](src/engine/)은 60Hz 틱을 누적하고 엔티티 등록, 입력 스냅샷, 물리 충돌과 액션 전이를 처리한다. 물리 좌표는 16.16 논리 픽셀 단위다. 경기 규칙은 엔진 콜백으로 연결한다. 렌더러와 에셋·오디오 모듈은 포트 API를 사용한다.

## 빌드와 실행

ARC-FTNM 루트에서 실행한다. Python, CMake, Ninja, [MMIX 툴체인](../../README.md#빌드), FFmpeg와 Python 패키지 `Pillow`, `resvg-py`가 필요하다.

```sh
python -m pip install Pillow resvg-py
python apps/haikyu/build.py
python apps/haikyu/run.py
python apps/haikyu/run.py --runner ./nnix-runner
```

빌드 스크립트는 워크스페이스의 `build/haikyu-mmix/`에 `haikyu.app`과 `haikyu.pak`을 생성한다. 두 파일을 SD 카드 루트에 두고 NNIX 메뉴에서 `haikyu`를 선택한다. 실행 도구를 지정하면 `.app`의 절대 경로를 전달하며, 실행 환경은 같은 출력 디렉터리의 `.pak`도 SD 루트에 제공해야 한다. 첫 빌드에서 `--toolchain <파일>`로 별도 CMake 툴체인을 지정할 수 있다. 다른 툴체인으로 바꿀 때는 `--build-dir <디렉터리>`로 새 출력 경로를 지정한다.

## 할 일

- [x] 게임이 사용하는 브라우저 API를 C 헤더로 선언
- [x] 원본 에셋 디렉터리 복사
- [x] NNIX 릴리스 빌드 및 실행 스크립트 작성
- [x] 엔진의 60Hz 루프, 엔티티·입력 상태와 물리·충돌 이식
- [x] 레이어·스프라이트 렌더러, 에셋 로더와 오디오 제어 이식
- [x] NNIX 단조 시계와 프레임 예약, 조이스틱과 키 이벤트 연결
- [x] 800×450 논리 화면을 HDMI에 표시하고 Canvas 그리기 및 스프라이트 렌더링 연결
- [x] PNG·SVG·음원 에셋을 NNIX에서 읽을 형식으로 변환하고 효과음·BGM을 PCM으로 재생
- [ ] 선수별 히트박스와 능력치, 서브·리시브·스파이크·블로킹·다이빙, 득점과 세트 규칙을 엔진에 연결
- [ ] AI 낙하지점 예측과 1P 대 AI 경기 연결
- [ ] 캐릭터 선택, 경기 HUD, 조작·음향 설정과 파일 저장 연결
- [ ] 두 번째 입력 장치를 연결해 2인 대전 지원
- [ ] 사용할 에셋의 배포 조건을 확인하고 실기에서 프레임 속도와 조작 타이밍 확인

## NNIX 미리보기

`W`로 타이틀과 코트 화면을 전환하고, 코트에서 스틱을 좌우로 움직이면 왼쪽 선수의 위치와 방향이 바뀐다. `X`로 NNIX 메뉴에 돌아간다. HDMI는 800×450 논리 화면을 화면 안쪽에 비율을 유지해 배치한다. `haikyu.pak`은 원본 경로별 RGBA 이미지와 11025Hz 16비트 스테레오 PCM을 담는다. 효과음은 RAM에서 섞고, 배경음악은 SD에서 블록 단위로 읽는다.
