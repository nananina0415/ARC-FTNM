# VM 성능 측정

VM이 라즈베리파이 3에서 느린 원인을 해석기 비용, 해석기 밖 스레드(화면·소리), 게스트 작업량으로 나눠 측정한다.

## 도구

- 파이(Alpine aarch64): `perf stat`(cycles, instructions, branch-misses, cache-misses), `perf record -g`(프레임 포인터) → `perf report`·`perf annotate`. `apk add --no-cache perf`(LLVM 라이브러리 때문에 부팅 파티션 캐시에 넣지 않는다).
- PC(Windows): `samply record --save-only --unstable-presymbolicate`. windows-gnu 빌드는 디버그 정보가 실행 파일의 DWARF라 `bench/samply_top.py`가 MSYS2 `addr2line`으로 함수 이름을 붙인다.
- 측정용 빌드: `cargo build --profile profiling --features stats`(디버그 심볼, `--stats`). 파이용은 `PROFILE=profiling vm-alpine-build.sh`(프레임 포인터를 켠다).
- `--stats <접두어>`: opcode별 실행 수, 명령 읽기·RAM·장치별 MMIO 접근 수, 스캔아웃·화면 스레드 시간, 게스트 PC 표본(`.pcs`).
- `--input-script <파일>`: 명령 수에 맞춰 USB 조이스틱 입력을 바꿔 같은 실행을 재현한다.

## 작업 부하

| 이름 | 내용 | 입력 |
|---|---|---|
| W1 부팅 | ROM → nnix 메뉴, 4억 명령 | 없음 |
| W2 해석기 | `bench/interp.c`(alu, mem, call, branch)를 `mmo` 도구로 실행. `bench/build.sh`로 빌드 | 없음 |
| W3 둠 | 메뉴에서 DOOM 실행, 타이틀과 내장 데모 | `bench/doom.input`(파이 p2는 `pi-doom.input`) |
| W4 2048 | 메뉴에서 2048 실행, 게임 시작 뒤 몇 번 밀기 | `bench/2048.input`(파이 p2는 `pi-2048.input`) |

## 결과

### 파이 3 `perf stat`: 블록 번역(JIT) 빌드, 같은 실행 파일의 `--no-jit`과 비교

| 작업 부하 | 실행 | 호스트 명령 | 게스트 1개당 호스트 명령 | 사이클 | 분기 예측 실패 | task-clock | 경과 |
|---|---|---|---|---|---|---|---|
| W1 부팅 4억 | JIT | 207.7억 | 52 | 243.8억 | 0.2억 | 30.5초 | 28.7초 |
| W1 부팅 4억 | 해석기 | 479.5억 | 120 | 444.4억 | 2.3억 | 53.2초 | 53.2초 |
| W3 둠 30억 | JIT | 1,281.5억 | 43 | 1,716.4억 | 6.2억 | 257.7초 | 193.2초 |
| W3 둠 30억 | 해석기 | 3,592.7억 | 120 | 3,407.6억 | 25.2억 | 396.0초 | 396.4초 |

- JIT의 호스트 명령·사이클·task-clock에는 번역 스레드가 포함된다(W3에서 번역 64.5초, 블록 13,304개). 경과 시간은 기계 스레드 기준이다.
- 이 측정에서 사이클 ÷ task-clock은 0.67~0.86 GHz로, `cpufreq` 기록(대부분 1.2 GHz)과 맞지 않는다.

### 파이 3 `perf stat`: 해석기 개편 빌드(ARCH_STUDY 1~5번)

| 작업 부하 | 게스트 명령 | 호스트 명령 | 게스트 1개당 호스트 명령 | 사이클 | 분기 예측 실패 | 경과 |
|---|---|---|---|---|---|---|
| W1 부팅 (mmix-vm) | 4억 | 465.0억 | 116 | 433.3억 | 2.7억 | 36.1초 |
| W3 둠 (mmix-vm) | 30억 | 3,485.2억 | 116 | 3,311.0억 | 26.2억 | 276.2초 |

- 파이의 클럭은 측정 중 600 MHz~1.2 GHz 사이에서 바뀔 수 있다(`cpufreq/stats/time_in_state`). 빌드 사이 비교는 사이클과 호스트 명령 수로 한다. 위 측정은 1.2 GHz로 돌았다(사이클 ÷ 경과).
- 함수별 self 시간(W1): `Cpu::run`(짧은 처리 경로 인라인) 84.5%, `pop` 5.6%, `SystemBus::load` 4.5%, `ICache::switch` 2.9%, `Cpu::general`(해석 틀) 0.5%.
- W3 게스트 명령 중 짧은 처리 경로가 맡지 않는 것은 1% 미만이다(opcode 통계, `--stats`). 남은 비용은 명령마다 하는 명령어 캐시 조회, opcode 분기(분기 예측 실패가 게스트 명령 1개당 약 0.87번), 레지스터 읽기·쓰기다.

### 파이 3 `perf stat`: 1차 측정 빌드(커밋 7821780, 1.2 GHz)

| 작업 부하 | 게스트 명령 | 호스트 명령 | 게스트 1개당 호스트 명령 | IPC | 분기 예측 실패 | 초당 게스트 명령 |
|---|---|---|---|---|---|---|
| W2 alu (mmo) | 1,800만 | 126.6억 | 703 | 1.07 | 0.08% | 183만 |
| W2 mem (mmo) | 3,400만 | 283.0억 | 832 | 1.09 | 0.15% | 156만 |
| W2 call (mmo) | 2,700만 | 193.2억 | 715 | 1.04 | 0.24% | 132만 |
| W2 branch (mmo) | 2,300만 | 161.1억 | 700 | 1.04 | 0.20% | 179만 |
| W1 부팅 (mmix-vm) | 4억 | 1,135.8억 | 284 | 1.05 | 0.50% | 428만 |
| W3 둠 (mmix-vm) | 30억 | 9,023.7억 | 301 | 1.05 | 0.51% | 365만 |
| W4 2048 (mmix-vm) | 20억 | 5,894.2억 | 295 | 1.02 | 0.64% | 370만 |

- 캐시 미스와 분기 예측 실패는 적고 IPC는 1 안팎이다. 시간은 게스트 명령마다 실행하는 호스트 명령 수에서 나온다.
- 커널 시간은 0.1% 미만이다(perf record). 리눅스 위에서 도는 비용은 원인이 아니다.

### 파이 3 함수별 self 시간 (`perf record`, 1차 측정 빌드)

| 함수 | W1 (mmix-vm) | W3 (mmix-vm) | W4 (mmix-vm) | alu (mmo) |
|---|---|---|---|---|
| `Cpu::step`(디코딩, 피연산자, 실행 분기 인라인) | 45.1% | 43.0% | 43.4% | 15.8% |
| `Ram::read` | 13.2% | 14.0% | 13.1% | — |
| `Cpu::install_operands` | 12.4% | 14.4% | 14.9% | 6.8% |
| `SystemBus::load` | 9.9% | 8.2% | 8.1% | — |
| `Cpu::finish`(예외, rC·rI·rU 카운터) | 9.3% | 9.0% | 9.4% | 3.6% |
| `Machine::run` | 5.4% | 5.1% | 4.9% | — |
| `SystemBus::store` | 0.3% | 1.4% | 4.0% | — |
| `FrameConvert::convert` | — | 3.2% | — | — |
| `SparseMem::fetch`(mmo 도구의 메모리) | — | — | — | 43.5% |
| `mmo::main` | — | — | — | 27.7% |

- 1차 측정 빌드의 `Ram::read`는 바이트를 하나씩 읽어 이어 붙이는 루프가 대부분이다.
- `mmo` 도구는 해석기 밖(자체 메모리 `SparseMem`, 주 루프)이 71%를 써서 W2는 해석기 비용만 보는 기준으로 쓸 수 없다.

### PC W3 둠 (samply, 함수별 self 시간, 1차 측정 빌드)

- `Cpu::step` 34.1%, `execute` 6.8%, `install_operands` 5.7%, `count`·`finish` 6.2%.
- RAM 경로(`Ram::read`와 그 바이트 접기, `load`, `contains`, `fetch`, `set_byte`, `mmio_offset`) 약 27%.
- 화면 변환(`FrameConvert::convert`) 1.0%. 커널 1.4%.
- PC 측정용 빌드 속도: W1 초당 7,130만, W3 6,040만, W4 5,990만 명령.
