# VM 실행 구조 개편: 참고 자료와 반영 여부

측정 결과(`PERF_PLAN.md`)를 기준으로 에뮬레이터·VM 자료에서 가져올 것과 가져오지 않을 것을 나눈다.

## 기준

- FPGA용 바이너리(BIOS, nnix, 앱)가 VM에서 그대로 돈다. 바이너리가 보는 동작(명령 의미, MMIO 레지스터)만 맞추고, VM 안쪽은 FPGA·mmix-sim의 하드웨어 구조를 따르지 않고 호스트 자료구조로 만든다.
- 파이 3 W1에서 게스트 명령 하나에 호스트 명령 284개를 쓴다(IPC 1.05, 분기 예측 실패 0.50%, 커널 0.1% 미만). 효율적인 해석기는 VM 명령 하나에 7.6~15.8개를 쓴다(Ertl & Gregg 2003, 7절의 Gforth·OCaml 수치). 줄일 것은 분기 예측 실패가 아니라 명령마다 실행하는 호스트 명령 수다.
- 시간 비중(파이 W1): 해석·실행(`step`, `install_operands`) 57%, 메모리 경로(`Ram::read`, 버스 `load`) 23%, 뒤처리(`finish`) 9%, 실행 루프 5%.

## 반영할 것

### 1. 한 번 해석한 명령을 다시 쓰는 해석기

- 게스트 코드를 처음 실행할 때 명령마다 처리 함수와 미리 뽑은 피연산자(레지스터 번호, 즉치값, 분기 대상)를 담은 항목으로 바꿔 두고, 다시 만나면 해석 없이 실행한다. 근거: QEMU가 해석기보다 빠른 이유로 든 "명령을 한 번만 읽고 해석한다"(Bellard 2005, 1절), 효율적인 해석기가 프로그램을 평평한 VM 코드로 바꿔 두는 구조(Ertl & Gregg 2003, 2절).
- 항목은 게스트 주소 기준 표(페이지 단위)에 두고, 분기 대상은 표 위치로 바로 잇는다(QEMU의 블록 연결, 3.4절에 해당).
- 코드가 바뀌면 그 페이지의 항목을 버린다. 해석해 둔 코드가 있는 페이지를 표시해 두고, store가 그 페이지에 닿으면 무효화한다(QEMU 3.6절의 페이지 쓰기 보호·페이지별 코드 표시와 같은 목적을 명시적 확인으로 한다). 커널이 앱을 새로 싣는 경우가 여기에 해당한다.
- 처리 함수는 opcode별로 필요한 피연산자만 읽는다. 명령마다 모든 칸을 채우는 지금의 `Ctx`·`install_operands`(mmix-sim의 일반화된 틀)는 없앤다. 근거: wasm3가 연산마다 고정 시그니처 함수를 두고 필요한 상태만 인자로 넘기는 구조.
- 실행 연결은 안정판 Rust에서 되는 방식(함수 포인터 표를 도는 루프)으로 한다.

### 2. 카운터·인터럽트는 블록 경계에서

- rC는 실행한 명령 수로 GET 때 계산하고, rU는 패턴이 설정됐을 때만 센다. FPGA는 rC·rI·rU를 저장 칸으로만 둔다(`mmix-fpga/pseudo/cpu/reg/reg.pseudo` 345행).
- rI는 0이 되는 시점(남은 명령 수)을 기한으로 두고, 블록이 기한을 넘을 것 같으면 그 블록만 한 명령씩 실행해 정확한 지점에서 세운다. 근거: QEMU가 인터럽트를 블록 안에서 확인하지 않고 블록 연결을 끊어 주 루프에서 처리하는 방식(3.8절), rv8의 JIT 코드 안 instret 갱신 선택지(`--update-instret`).
- 동적 trap(rQ∧rK) 확인은 rQ·rK가 바뀔 때만 한다. 시스템 제어 이벤트(꺼짐·폴트)도 시스템 제어에 쓸 때만 확인한다.
- 산술 예외 처리(`finish`)는 예외를 낼 수 있는 처리 함수에서만 부른다.

### 3. 게스트 RAM은 호스트 메모리 한 덩어리

- 게스트 RAM [0, 1 GiB)를 호스트 메모리 한 덩어리로 잡고(쓰지 않은 페이지는 OS가 실제로 잡지 않는다), load/store는 기준 주소 + 오프셋으로 바로 읽고 쓴다. 빅엔디언은 `u64::from_be_bytes` 등으로 한 번에 바꾼다. 근거: yuzu fastmem이 게스트 주소 공간을 호스트에 고정 오프셋으로 매핑하고, 소프트웨어 페이지 표(약 10개 명령, 메모리 읽기 2번) 대신 범위 확인 + 읽기 1번(명령 3+1개)으로 줄인 것.
- MMIO는 주소가 2^48 이상일 때만 장치로 보낸다(비교 한 번). 부트 겹침([0, 2^16)이 ROM)은 boot=1인 동안에만 따로 확인한다.
- 원본 창(64 KB)처럼 메모리처럼 쓰는 장치 영역은 장치 함수를 거치지 않고 직접 접근한다. 레지스터만 장치 함수로 보낸다.

### 4. 레지스터 스택은 늘어나는 호스트 벡터

- 로컬 레지스터를 링(256칸)과 `M8[rS]` 내보내기 대신 늘어나는 벡터 하나에 두고, rO·rS·rL은 벡터 안 위치로 다룬다. PUSHJ·POP은 위치만 옮긴다. 근거: QEMU SPARC가 레지스터 윈도우 전체를 배열 하나(`regbase`)에 두고 현재 윈도우를 포인터(`regwptr`)로 가리키며, 윈도우 전환을 복사 없이 포인터 이동으로 하는 구조(`target/sparc/cpu.h`, `win_helper.c`의 `cpu_set_cwp`).
- 게스트가 레지스터 스택 영역의 메모리를 load/store로 만지거나 SAVE/UNSAVE를 실행할 때만 그 영역을 메모리와 맞춘다.
- 맞춰야 하는 곳: 그 영역에 대한 load/store, SAVE/UNSAVE, GET/PUT rO·rS·rL, 커널이 그 영역을 버퍼로 넘기는 경우, 게스트가 그 주소에 쓴 값이 이후 POP·UNSAVE로 돌아오는 경우, 벡터가 끝없이 커지는 경우(상한). 위치는 포인터가 아니라 벡터 색인으로 둔다(벡터가 다시 잡히면 포인터가 무효가 된다).

### 5. 화면은 표시할 때 한 번에 합친다

- 변환기가 게스트 RAM의 출력 버퍼에 RGB를 쓰고 HDMI 흉내가 다시 읽어 복사하는 대신, 화면 스레드가 표시할 때 8비트 원본 + 팔레트 + 글자 마스크 자리의 출력 버퍼 화소를 호스트 화면에 바로 합친다. 기계 스레드는 원본과 팔레트를 넘기기만 한다.
- 게스트가 출력 버퍼에 그린 글자는 그대로 보이게 한다(마스크가 켜진 화소만 게스트 RAM에서 읽는다).

### 6. 명령 묶음 합치기(2단계, 측정 뒤)

- 1~5를 마친 뒤 게스트 PC 표본(`--stats`)으로 자주 붙어 나오는 명령 쌍을 찾아 한 처리 함수로 합친다. 근거: superinstructions(Casey 외 2003, Ertl & Gregg 2003 6.3절)와 rv8의 macro-op fusion. 블록 단위 해석 항목이 합칠 자리를 만든다.

## 반영하지 않을 것

| 자료·기법 | 내용 | 반영하지 않는 이유 |
|---|---|---|
| switch → threaded dispatch만 바꾸기 (Ertl & Gregg 2003) | 분기 예측이 좋아져 최대 2.02배 | 효과의 대부분이 간접 분기 예측 개선인데, 측정한 분기 예측 실패가 0.50%로 작다. 처리 함수 표는 1번에서 해석을 없애려고 쓰고, 예측 개선을 목표로 따로 손대지 않는다 |
| 동적 replication·동적 superinstruction (Ertl & Gregg 2003 6.3절, PLDI 2003) | 실행 중 기계어를 복사해 분기 지점을 늘림 | 실행 중 코드 복사, I-cache 비우기, 호스트별 코드가 필요하다. 예측 실패가 작은 지금은 이득이 작다 |
| Rust `become` 꼬리 호출 해석기 (Keeter 2026, wasm3) | 처리 함수 사이를 꼬리 호출로 이어 상태를 호스트 레지스터에 둠. M1에서 손으로 짠 어셈블리보다 빠름 | `become`은 nightly 전용이고 안정화 목표가 2027년이다. 인자를 레지스터에 다 담으려면 nightly 호출 규약(`rust-preserve-none`)도 필요하다. 안정판으로 쓸 수 있게 되면 1번의 실행 연결만 바꿔 다시 본다 |
| JIT (QEMU TCG·dyngen, copy-and-patch, Cranelift, rv8, box64, FEX) | 게스트 블록을 호스트 기계어로 번역. box64는 해석기 대비 5~10배 | 이번 개편에 넣지 않는다. 레지스터 256개와 레지스터 스택, 명령 단위로 정확한 rI·TRIP, MMIO 분기를 번역 코드에서 맞추는 일이 크다. `cranelift-jit`은 스스로 "매우 실험적"이라고 밝히고, copy-and-patch는 빌드 때 clang 목적 파일에서 조각을 뽑아야 하며, dyngen은 GCC 목적 파일에 묶여 있다. 1단계 해석기를 측정한 뒤 남은 병목으로 다시 정한다 |
| fastmem의 페이지 폴트와 backpatching (Dolphin, yuzu, dynarmic) | 매핑 안 된 접근을 폴트로 잡아 번역 코드를 느린 경로로 고침 | 번역 코드를 고치는 기법이라 해석기에는 쓸모가 적다. MMIO가 2^48 이상이라 비교 한 번으로 가를 수 있다 |
| 소프트웨어 MMU·TLB (QEMU 3.5절) | 게스트 가상 주소 → 호스트 주소 변환 캐시 | 게스트에 가상 메모리가 없다(FPGA와 같다) |
| 지연 조건 코드 (QEMU 3.3절) | 플래그를 필요할 때 계산 | MMIX에는 조건 코드 레지스터가 없다. 산술 예외만 2번처럼 낼 수 있는 명령에서 처리한다 |
| 레지스터 윈도우 넘침을 게스트 trap으로 처리 (SPARC) | 넘칠 때 게스트 trap 처리기가 메모리에 내보냄 | MMIX는 넘칠 때 하드웨어(VM)가 내보내는 구조라 게스트 처리기가 없다. 4번처럼 VM이 벡터로 흡수한다 |

## 단계

1. 1~5번(해석기 개편). `PERF_PLAN.md`의 같은 작업 부하로 다시 재고, 게스트 명령당 호스트 명령 수를 수십 개 이하로 낮추는 것을 목표로 한다.
2. 6번(명령 묶음 합치기).
3. JIT 여부를 다시 정한다.

## 자료와 읽은 범위

| 자료 | 읽은 범위 |
|---|---|
| Ertl & Gregg, *The Structure and Performance of Efficient Interpreters*, JILP 5 (2003) | 1~6쪽(서론, 2절), 18~22쪽(5.2.6~8절) |
| Ertl & Gregg, *Optimizing Indirect Branch Prediction Accuracy in Virtual Machine Interpreters*, PLDI 2003 | 1쪽(초록, 서론) |
| Casey, Gregg, Ertl, Nisbet, *Towards Superinstructions for Java Interpreters*, SCOPES 2003 | 1쪽(초록, 동기) |
| Rohou, Swamy, Seznec, CGO 2015 | python-dev 토론 두 글(논문 본문은 읽지 않음) |
| Bellard, *QEMU, a Fast and Portable Dynamic Translator*, USENIX ATC 2005 | 전체 |
| Xu & Kjolstad, *Copy-and-Patch Compilation*, OOPSLA 2021 | arXiv HTML 앞부분 원문, 5.2절 이후는 요약 |
| wasm3 `docs/Interpreter.md` | 전체 |
| Keeter, *A tail-call interpreter in (nightly) Rust* (2026) | 전체 |
| Rust unstable book `explicit_tail_calls`, Trifecta Tech *Rust should have stable tail calls* (2026) | 전체 |
| yuzu fastmem 글 | 전체 |
| Dolphin issue 12762 | 전체 |
| DuckStation fastmem 커밋, Dolphin 2603 진행 보고, dynarmic `docs/Design.md` | 읽지 못함(인증서 오류, HTTP 500, 404) |
| rv8 README, CARRV 2017 슬라이드 | README 전체, 슬라이드 1~14쪽 |
| *Emulating aarch64 in software using JIT compilation and Rust* (2025) | 전체 |
| Cranelift 사이트, `cranelift-jit` README | 전체 |
| box64 man 페이지, FEX README·`docs/SourceOutline.md` | 전체 |
| QEMU `target/sparc/cpu.h`, `win_helper.c` | 레지스터 윈도우 부분 |
