# MMIX CPU 구현 계획

mmix-vm의 CPU 해석기(`src/cpu/`)를 MMIX 전체 명령 집합으로 구현한다. 단계마다 체크하고 커밋한다.

## 기준

- FPGA용으로 빌드한 바이너리(BIOS ROM, nnix 커널, 앱)가 VM에서 그대로 돌아야 한다. 모든 선택은 이것을 먼저 따진다. 그래서 특권 모드와 가상 주소 변환은 두지 않고, 모든 주소는 물리 주소이며 모든 명령은 어느 주소에서나 실행된다.
- VM은 FPGA보다 많은 명령과 동작을 지원해도 된다(VM용 앱이 FPGA에서 돌지 않는 것은 괜찮다). FPGA가 폴트로 멈추는 경우(미지원 명령, enable된 trip)는 VM이 MMIX 사양대로 실행한다.
- 명령 의미, 레지스터 스택, SAVE/UNSAVE 형식은 Knuth의 MMIXware(`mmix-fpga/.tools/mmix`의 `mmix-sim.w`, `mmix-arith.w`)를 따른다.
- TRAP, 동적 trap, RESUME 1처럼 사용자 모드 시뮬레이터에 없는 동작은 MMIX 사양(`mmix-doc.w`)을 따른다.
- FPGA 관례인 HALT(`#00000000`)는 설정으로 켠다(기본 켜짐).
- 정수·논리·바이트 단위 연산은 Rust 정수 연산자(wrapping·overflowing, u128·i128, count_ones, saturating_sub)로 구현한다.
- 부동소수점은 x86-64와 AArch64의 `asm!` 매크로로 구현한다. 연산마다 반올림 모드 설정, 연산, 예외 플래그 읽기를 하고, MMIX와 하드웨어가 다른 부분(NaN 전파, 언더플로 판정, FIX 오버플로 값, FREM·FCMPE·short float)은 Rust 코드로 맞춘다. 두 아키텍처 밖의 대상은 빌드 오류다.
- 메모리와 장치는 `Bus` 트레이트로 CPU 밖에 둔다.
- 동작 확인(테스트 실행, mmix.exe 대조)은 요청받을 때 한다. 단계마다 빌드(`cargo build`, `cargo test --no-run`)는 한다.

## 단계

- [x] 1. 뼈대: `Bus` 트레이트, 특수 레지스터 번호, 256개 opcode 표(이름·피연산자 형식·셋째 피연산자), CPU 상태, 명령 읽기·해독·피연산자 설치, 목적 레지스터 설치(rL 늘리기), 레지스터 링과 `stack_store`/`stack_load`
- [x] 2. 정수·논리·바이트 단위 연산: ADD·SUB·ADDU·SUBU·2ADDU~16ADDU·NEG(U), MUL(U)·DIV(U)(rH·rR·rD), CMP(U), SL(U)·SR(U), AND·OR·XOR 계열, MUX(rM), SADD, MOR·MXOR, BDIF·WDIF·TDIF·ODIF, SET·INC·OR·ANDN 와이드 즉치, CS·ZS, 정수 예외(V·D)
- [x] 3. 제어 흐름과 캐시 관리: B·PB 분기, JMP, GO, GETA, SWYM, SYNC, PRELD·PREGO·PREST·SYNCD·SYNCID(`Bus` 알림)
- [x] 4. 메모리 접근: LD·LDU(바이트~옥타), LDHT·STHT, ST·STU(부호 있는 store의 V), STCO, CSWAP(rP), LDUNC·STUNC
- [x] 5. 레지스터 스택과 특수 레지스터: PUSHJ·PUSHGO·POP, SAVE·UNSAVE, GET, PUT(rA·rL·rG 제약, 읽기 전용 rN·rO·rS)
- [x] 6. 부동소수점(asm 매크로): FADD·FSUB·FMUL·FDIV·FSQRT·FREM·FINT, FIX·FIXU, FLOT·FLOTU·SFLOT·SFLOTU, FCMP·FUN·FEQL·FCMPE·FUNE·FEQLE(rE), LDSF·STSF, 반올림 모드(rA·Y 필드)와 예외 이벤트
- [x] 7. 인터럽트: trip(rA enable, TRIP, rW·rX·rY·rZ·rB), TRAP(rT, rWW·rXX·rYY·rZZ·rBB, rK), RESUME 0·1(ropcode), 동적 trap(rQ·rK·rTT), rC·rU·rI 카운터, rN
- [x] 8. 디스어셈블러·실행 추적, mmix.exe(MMIXware)와 결과를 맞춰 보는 도구

## mmix.exe와 맞춰 보기

`src/bin/mmo.rs`(`mmo`)는 mmixal이 만든 `.mmo`를 mmix-sim과 같은 규칙으로 적재해 VM CPU로 실행한다. 시스템 호출은 Halt, Fputs, Fwrite(StdOut·StdErr)만 흉내 내고, `--trace`는 실행한 명령을 표준 오류에 낸다.

```powershell
$T = "..\mmix-fpga\.tools\mmix"
& "$T\mmixal.exe" prog.mms
& "$T\simbuild\mmix.exe" prog.mmo > sim.txt
cargo run --bin mmo -- prog.mmo > vm.txt
Compare-Object (Get-Content sim.txt) (Get-Content vm.txt)
```
