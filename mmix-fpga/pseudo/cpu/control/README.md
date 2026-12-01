# 파이프라인 제어

Control은 7단계 파이프라인 IF → ID → RF → PRE → EX → POST → WB의 진행/멈춤/비움을 정한다.
reset vector 0에서 시작하며 HALT와 FAULT에서는 reset까지 정지한 명령의 PC를 `pc`에 유지한다.

| 단계 | 위치 | 동작 |
|---|---|---|
| IF | Fetch, 페치 버퍼(`fb0`·`fb1`) | 요청 PC로 I-cache를 읽어 두 명령을 받는다. 버퍼에 넣는 클록에 분기 예측으로 다음 요청 주소를 정한다 |
| ID | 버퍼 첫 칸 + CPU의 ID 해독기 | 레지스터 읽기 번호를 낸다 |
| RF | `rf_*`, `rv_*` | 레지스터 블록 RAM 값이 나온다. 들어온 첫 클록에 값을 받아 두고(`rv_*`) WB 값을 전달받는다 |
| PRE(연산 전처리) | `pre_*`, `pv_*`, CPU의 PRE 해독기 | 해독, 단독 실행·load-use·미지원 판정, 피연산자 수집과 즉치 선택, EX 피연산자의 전달 경로 선택 |
| EX(연산) | `ex_*`, ALU | ALU, 유효 주소, 분기 조건과 목표, PC+4. PRE가 담아 둔 레지스터 값으로 연산만 한다 |
| POST(연산 후처리) | `post_*`, CPU의 POST 해독기 | rA·rH·rR·rJ·특수 레지스터 쓰기, 레지스터 스택 명령, load/store 요청, 예측 실패·trip 판정, fault·HALT·방향 전환 |
| WB | `wb_*` | 레지스터 쓰기. load·store는 메모리 응답을 여기서 기다린다 |

## 흐름 제어: 락

기다리는 단계는 락을 잡고, 기다리던 신호가 오면 락이 저절로 풀린다. 락은 "그 단계에 기다리는 일이 있는
명령이 들어와 있다"는 레지스터 값이고, 대기는 `락 AND NOT(도착 신호)`다. 진행 여부를 단계마다 다시 판단하지 않는다.

| 단계 | 락 | 도착 신호 |
|---|---|---|
| WB | 메모리 명령(`wb_mem`) | `memory.res_valid` (오류 응답 포함. 정지는 `mem_fault`가 한다). Memory가 레지스터에서 낸다 |
| POST | load/store(`post_mem`) | `memory.req_ready` |
| POST | 단독 실행 명령(`post_serial`) | GET/PUT 완료, StackControl retire/retry |
| EX | ALU 명령(`ex_alu`, 미지원·무효 제외) | `alu.ready` |
| PRE | load-use(읽을 번호를 EX·POST·WB의 load가 씀) | 그 load의 `res_valid` |
| PRE | 단독 실행 명령 | EX·POST·WB가 빔 |

각 단계는 앞(출구 쪽) 단계들의 대기를 OR한 `hold_*`로만 멈춘다(`hold_post`=WB, `hold_ex`=WB·POST,
`hold_pre`=WB·POST·EX, `hold_rf`=WB·POST·EX·PRE. ID 소비도 `hold_rf`). hold가 0이면 한 칸 나아가고
1이면 그대로 있으며, 비어 있어도 뒤 명령을 받지 않는다. HALT와 fault는 정지로 끝나므로 락이 풀리지 않는다.

## 책임 분리: EX는 연산만

EX는 상태를 쓰지 않고 판정도 하지 않는다. EX의 입력(ALU 선택, 피연산자, 분기 조건·오프셋·기준 주소)은
모두 PRE가 담아 둔 레지스터 값이다. EX 피연산자 앞에는 바로 앞 명령의 POST 값을 고르는 2:1 선택만 있고,
그 선택 신호(`ex_fwd*`)도 PRE가 정해 둔 레지스터 값 하나다. 거짓 조건의 CS*도 결과로 옛 $X를 내므로
(PRE가 $X를 읽어 넘긴다) 선택에 쓰기 여부(`post_write`)가 끼어들지 않는다.

- PRE: 명령을 해독하고 단독 실행·load-use·미지원(DIVU의 rD ≠ 0)을 판정한다. 피연산자를 모으고 즉치를 고른다.
- EX: 결과 값, V·D 이벤트, rH·rR 값, 분기 조건 결과와 목표, 유효 주소를 POST로 넘긴다.
  나눗셈기는 PRE가 담은 `ex_div`와 `ex_full`로만 시작한다. 버려지거나 미지원인 명령도 시작할 수 있으나
  결과는 POST가 쓰지 않고, 다음 DIV는 나눗셈기가 빌 때까지 기다린다.
- POST: 받은 결과로 상태를 쓰고 fault·HALT·방향 전환을 처리한다. 앞 명령(WB)이 끝나는 클록에만 처리하므로
  WB의 데이터 접근 오류가 뒤 명령보다 먼저 정지시킨다.
- POST가 방향을 바꾸거나 정지하는 클록에 EX·PRE·RF·ID의 뒤 명령은 `kill`로 비운다.
  EX·PRE는 부수효과가 없으므로 비우기만 하면 된다.

"EX는 연산만"은 계산 명령에 해당한다. 계산 명령이 아닌 명령은 그 명령의 일을 PRE·EX·POST에 나눈다.

| 명령 | PRE | EX | POST |
|---|---|---|---|
| GET | 번호·허용 판정, 특수 레지스터 읽기 번호 | 같은 번호로 값을 받는다(`post_aux`) | WB로 넘긴다 |
| PUT | 번호·값 허용 판정, 값 고르기(PRE가 받아 둔 $Z) | — | 특수 레지스터 쓰기 |
| 레지스터 스택·TRAP | 단독 실행 판정 | 목표 주소·PC+4 | StackControl의 준비·실행·완료 유닛이 칸 단위로 나눠 처리(아래) |

## 페치 버퍼와 분기 예측

Fetch는 요청 PC의 명령과, 같은 라인 안이면 그 다음 명령을 함께 낸다. Control은 이를 페치 버퍼 두 칸(`fb0`·`fb1`)에
넣고 ID는 첫 칸을 한 클록에 하나씩 가져간다. 버퍼는 두 칸을 한꺼번에 채우므로 빈 뒤에만 채운다.

버퍼에 넣는 클록에 두 명령을 예측(`BranchPredict`)한다. PB*(opcode bit 4)와 JMP는 taken으로 보고 PC + 오프셋을,
그 밖에는 다음 PC를 다음 요청 주소로 골라 `fetch_pc`에 담는다. 요청은 다음 클록에 `fetch_pc`로 낸다.
그래서 I-cache 명령 → 오프셋 덧셈 → 다음 요청 주소가 한 클록에 이어지지 않는다. 첫 명령이 taken으로
예측되면 둘째 명령은 버린다. 페치 오류 응답을 넣으면 방향 전환까지 더 요청하지 않는다(`fetch_stop`).

정지(HALT·fault)한 뒤에도 Fetch를 flush한다. 정지 직전에 받아들여진 요청이 캐시 미스로 AXI 읽기를
시작하지 않게 하려는 것이다. 이미 낸 읽기는 끝까지 받고, `done`/`fault`는 그 뒤에 1이 된다.

## 방향 전환

POST가 다음 경우에 방향을 바꾸며 EX·PRE·RF·ID와 페치 버퍼를 비우고 새 주소를 바로 요청한다. 예측 실패는 EX가 낸 분기 조건 결과(`post_taken`)와
예측(PB*·JMP는 taken)을 POST에서 비교한다. 예측 실패와 GO는 그 명령이 POST에 들어온 첫 클록(`post_new`)에
바꾸며 앞 명령(WB)을 기다리지 않는다. 명령 자신은 WB가 끝날 때까지 POST에 남는다. 단독 실행 명령은
완료하는 클록에 바꾼다(앞 명령은 이미 모두 끝났다).

| 경우 | 새 주소 |
|---|---|
| B*/PB* 예측 실패 | taken이면 목표, 아니면 PC+4 |
| GO | $Y+$Z |
| 단독 실행 명령 완료 | PUSHJ·POP은 상대 목표, PUSHGO는 $Y+$Z, TRAP은 rT, 그 밖은 PC+4 |
| StackControl retry(L을 늘린 뒤 다시 실행) | 같은 명령 |

조건 분기는 읽기 포트 r1로 $X를 읽는다. JMP는 XYZ 전체를 오프셋으로 쓰며 조건은 검사하지 않는다.
앞/뒤 방향은 opcode bit 0으로 해석하고 기준 주소는 분기 명령의 PC다. 목표 덧셈은 ALU와 분리한
`RelativeAddress`로 한다(ID용과 EX용 각각). EX의 `Branch` 안에 `condition::Condition`이 있고 ALU의
`Cond`도 같은 정의를 별도로 인스턴스화한다. 기준 주소는 PRE가 고른다(PUSHJ는 현재 PC, POP은 rJ).
rJ는 PUSH(단독 실행)만 바꾸고 그 뒤 명령은 비우므로 PRE에서 읽은 값이 실행 시점의 값이다.

## 데이터 위험

레지스터 번호는 논리 번호로 비교한다. α, L, G를 바꾸는 명령은 모두 단독 실행하고 뒤 명령을 비우므로
파이프라인 안의 명령끼리는 번호와 슬롯의 대응이 같다.

PRE → EX로 넘기는 클록을 기준으로 앞 명령의 위치에 따라 처리한다.

| 앞 명령의 위치 | 처리 |
|---|---|
| EX (바로 앞) | `ex_fwd*`를 담아 두고, EX에서 그 명령의 POST 값(`post_value`)을 쓴다 |
| POST | PRE → EX로 넘길 때 POST 값을 저장한다 |
| WB | PRE → EX로 넘길 때 WB 값(load 응답 포함)을 저장한다 |
| 그보다 앞 | RF → PRE로 넘길 때와 PRE에 머무는 동안 WB 값을 받아 둔다. 더 앞은 Registers가 직전 클록 쓰기 값을 낸다(reg/README.md) |

- 레지스터 읽기 번호는 항상 ID 명령의 것이다(단독 실행 중에는 POST 명령의 것). RF는 들어온 첫 클록에 읽은 값을
  받아 두고(`rv_*`) 멈춘 동안 그 값을 쓴다. 그래서 RF가 멈출지가 읽기 번호에 끼어들지 않는다.
  RF에 들어왔다는 것은 앞 명령이 그 값을 바꿀 수 없다는 뜻이므로, 그 뒤 바뀌는 값은 WB 전달로만 받는다.
- 같은 번호를 여러 앞 명령이 쓰면 가까운 쪽(EX > POST > WB) 값을 쓴다. 거짓 조건의 CS*는 쓰지 않지만
  결과로 옛 $X를 낸다. POST·WB 전달은 `post_write`/`wb_write`가 0이라 그 앞 값을, EX 전달은 POST 값을 쓰며
  둘은 같은 값이다.
- load 결과는 WB에서 나오므로, EX·POST의 load나 응답을 받지 못한 WB의 load가 쓰는 번호를 읽는
  PRE 명령은 기다린다(load-use). 응답이 온 클록에 그 값을 받아 EX로 넘긴다.
  비교 대상은 읽기 포트 r1, r2 번호와 $X를 읽는 명령(일반 store, CS*)의 $X다.

## 단독 실행

GET, PUT, HALT와 `StackRequired`가 판정한 명령(PUSHJ/PUSHGO, POP, PUT rG, SAVE, UNSAVE, TRAP,
marginal `$X`에 써서 L을 늘리는 명령)은 POST에서 단독으로 실행한다. 판정은 PRE가 한다.
L·G를 바꾸는 명령은 모두 단독 실행이고 끝나면 뒤 명령을 비우므로, PRE에서 읽은 rL·rG로 판정해도 된다.

1. PRE에서 앞 명령이 모두 끝날 때(EX·POST·WB가 빌 때)까지 기다린 뒤 EX를 지나 POST로 간다.
   GET은 PRE를 떠나는 클록에 특수 레지스터 읽기 번호를 내고 EX에서 값을 받는다.
2. GET/PUT/HALT는 POST에 들어온 클록에 끝난다. 레지스터 스택 명령은 그 클록에 StackControl을 한 번 시작하고
   retire/retry/fault까지 POST에 머문다(`post_stack`). 그동안 레지스터 읽기 포트의 논리 번호는 POST 명령의 것이다.
3. 끝나면 뒤 명령을 비우고 다음 주소부터 다시 페치한다. retry면 같은 명령부터 다시 페치한다.

GET 값과 SAVE의 $X는 POST가 WB로 넘겨 명령의 레지스터 쓰기로 관찰된다.
단독 실행 명령은 PRE를 떠나는 클록에 전달할 앞 명령이 없으므로, 특수 레지스터 허용 판정과 PUT 값은
PRE가 받아 둔 $Z(`pre_held_r2`)로 정한다.
L 증가의 0 쓰기, hole, fill 같은 내부 쓰기는 StackControl이 직접 한다.

## 레지스터 스택

슬롯 구조는 [reg/README.md](../reg/README.md)를 따른다.

StackControl은 명령의 일을 칸(step) 단위로 나누고, 각 칸을 세 유닛이 차례로 처리한다. 유닛 사이에는
레지스터가 있어 세 칸이 동시에 진행한다.

| 유닛 | 단계 몫 | 하는 일 |
|---|---|---|
| 준비 `StackPrep` | PRE | 다음 칸 결정(상태 기계), 슬롯·특수 레지스터 번호·칸 수(spill n, fill m)·라인 마스크·새 L 계산, 읽기 번호 발행. L·G·rO·rS는 넘긴 칸까지 반영한 예정 값으로 계산한다 |
| 실행 `StackExec` | EX | 칸을 받은 첫 클록에 읽은 값을 받아 둔다. 쓸 값(hole, y, spill 라인, (rG,rA) 묶음, TRAP 값)과 새 rO·rS, 메모리 주소를 만든다 |
| 완료 `StackCommit` | POST | 칸의 첫 클록에 레지스터 칸·특수 레지스터·rL·rO·rG와 응답이 필요 없는 rS를 쓴다. 메모리 칸은 요청 수락과 응답까지 머물고, 응답 라인·워드를 응답 버퍼에 받는다. spill·SAVE의 rS는 응답이 성공한 뒤 쓴다 |

흐름 제어는 락이다. 완료 유닛이 메모리를 기다리면 실행·준비 유닛이 멈춘다. 준비 유닛은 다음 칸을 정하는 데
결과가 필요할 때(POP·UNSAVE의 hole 값 k, fill·UNSAVE의 메모리 응답) 넘긴 칸이 모두 끝날 때까지(drain)
기다린다. 레지스터 칸 쓰기가 남은 동안에는 읽기 칸을 넘기지 않는다(`dirty`). 특수 레지스터 버스는 번호가
하나라, 실행 유닛이 특수 레지스터 값을 받는 클록에는 다음 특수 레지스터 읽기 칸을 넘기지 않는다.

| 명령 | 칸 |
|---|---|
| L 늘리기 | `l[α+L]←0`, L+1 → `(미저장 칸 수 + L) mod 256 = 0`이면 SPILL → retry |
| SPILL | n = min(미저장 칸 수, 4 − (rS/8 mod 4))칸을 한 칸씩 읽어 라인으로 모음 → `M8[rS..rS+8n)←l[γ..γ+n)` 라인 쓰기 1회, 응답 후 rS+8n |
| FILL | rS−8m, 라인 읽기 1회 → 응답 대기 → 한 칸씩 `l[γ..γ+m)←M8[rS..rS+8m)`. POP은 m = min(rS 앞 라인 칸 수(rS 정렬이면 4), ring 빈칸), UNSAVE는 1 |
| PUSHJ/PUSHGO | (marginal이면 L 늘리기·SPILL 후 retry, X>=G면 L 늘리기·SPILL 후) `l[α+n]←n`, rJ←PC+4, L−(n+1), rO+8(n+1), PC←목표 |
| POP | y 읽기 → 빈 ring이면 FILL → hole 읽기 k(대기) → 미저장 칸 수 <= k이면 FILL → `L←min(k+X',G)`, L>k이면 `l[α-1]←y`, rO−8(k+1), PC←rJ+4YZ |
| PUT rG | 새로 글로벌이 된 칸을 한 칸씩 0으로 → G 갱신 |
| SAVE | L 늘리기 → hole을 쓰고 L←0 → 미저장 칸을 모두 SPILL → 글로벌, 특수 레지스터 12개, (rG,rA)를 한 워드씩 저장 → rO←rS, $X←rS−8 |
| UNSAVE | rS←($Z 정렬)+8 → (rG,rA), 특수 레지스터, 글로벌을 한 워드씩 읽어 복원(응답 대기) → FILL로 hole과 로컬 k개 → rO←rS, L←min(k,G) |

특수 레지스터는 GET/PUT 버스로 옮기고 rG만 직접 경로를 쓴다.

X<G인 PUSH는 일반 목적지와 같이 marginal이면 GROW를 거친다. X>=G인 PUSH는 GROW를 한 번
거쳐 n=L-1로 hole을 쓴다. `$X`가 목적지인 명령은 조건이 거짓인 CS*여도 먼저 L을 늘린다.
spill/fill은 MemoryAccess의 라인 경로(32바이트 라인 안 octa 여러 개)를 사용하며 접근 오류는 fault_reason bit 0이다.
ring이 256칸이고 L<=G<=255라서 레지스터 스택에는 범위 fault가 없다.

## 메모리·정지·오류

load/store는 POST에서 MemoryAccess에 요청하고, 수락되면 WB로 넘어가 응답을 기다린다.
주소(`post_address`)와 store 데이터(`post_store_data`)는 EX가 넘긴 값이다.
store 완료에는 AXI B 응답이 필요하다. MemoryAccess는 한 번에 한 요청만 처리하므로 다음
메모리 명령은 앞 응답을 받은 뒤 요청한다. 일반 store 데이터 $X는 읽기 포트 x에서 오고
STCO는 X 바이트 상수를 쓴다. 부분 접근의 폭과 확장 방식은 MemoryAccess에 전달한다.

store는 I-cache의 같은 라인을 무효화하지만, 이미 페치해 파이프라인에 있는 뒤 명령은 바꾸지 않는다.
자기 수정 코드는 MMIX 사양대로 SYNCID 등으로 동기화해야 하며 SYNCID는 아직 구현하지 않았다.

HALT는 정확한 TRAP 0,Halt,0(#00000000) 런타임 관례다. 그 명령이 POST에서 실행되는 클록에 정지한다.
fault는 POST에서 처리한다. 페치 오류·무효 명령·DIVU의 rD ≠ 0은 PRE가 판정해 표시로 넘기고(그 명령은 EX에서
ALU를 돌리지 않는다), GET/PUT/SAVE의 허용 범위와 enable된 산술 trip, 레지스터 스택의 접근 오류는 POST가 판정한다.
데이터 접근 오류는 WB가 응답을 받을 때 난다.
부호 있는 store(STB/STW/STT와 즉치형)는 EX에서 저장할 값이 그 크기의 부호 있는 범위를 벗어났는지 보고(`post_sv`), POST에서 ALU의 V와 같이 rA의 V 이벤트를 세우거나 V가 enable이면 trip으로 정지한다. trip이면 store를 요청하지 않는다.
rA/rH/rR 쓰기는 ALU 명령이나 부호 있는 store가 POST를 떠나는 클록에만 하고(부호 있는 store는 rA만), fault인 명령은 쓰지 않는다.
뒤 명령은 POST가 처리하는 클록에 `kill`로 막히므로 fault 뒤 명령의 부수효과는 남지 않는다. `done`/`fault`는 진행 중인 페치 AXI 읽기가
끝난 뒤 1이 된다.

fault_reason: bit 0=페치/데이터 접근, bit 1=미지원/무효 명령, bit 2=산술 trip.
오류 원인은 reset까지 유지한다.

CPU의 SpecialAccess는 PRE 명령의 번호와 값으로 실제 지원 레지스터와 rA/rG 쓰기 값을 판정한다(`pre_allowed`).
미지원 시스템 레지스터나 무효 형식은 fault_reason bit 1로 정지하며 레지스터 쓰기는 없다.
rA/rH/rR 쓰기와 ALU 결과의 $X 쓰기는 PRE가 ALU 명령으로 분류한 명령(`post_alu`)에만 한다.

파이프라인 제어는 Verilog를 생성했으며 시뮬레이션은 실행하지 않았다.

## TRAP과 SWYM

TRAP은 StackControl의 칸으로 한 단계씩 수행한다. 준비 유닛이 클록마다 한 단계를 넘기고,
특수 레지스터 쓰기는 그 칸이 완료 유닛에 닿은 클록에 일어난다.

| 단계 | 동작 |
|---|---|
| 0 | rWW←PC+4 |
| 1 | rXX←#80000000<<32 \| 명령어 |
| 2 | rYY←$Y (읽기 포트 1, 논리 번호) |
| 3 | rZZ←$Z |
| 4 | rBB←$255 (읽기 포트 1, 글로벌 슬롯) |
| 5 | $255←rJ (내부 쓰기) |
| 6 | rK←0, PC←rT, 명령 완료 |

특수 레지스터는 GET/PUT 버스로 쓴다. 레지스터 창과 L은 바꾸지 않으며 보존은 핸들러의
책임이다. RESUME은 아직 구현하지 않았으므로 핸들러에서 복귀할 수 없다.
SWYM은 X, Y, Z와 무관하게 아무 상태도 바꾸지 않고 PC+4로 진행한다. L도 늘리지 않는다.

## 주소 생성과 특수 레지스터 접근

GETA/GETAB는 RelativeAddress로 현재 명령 PC+offset을 계산해 `address_write_en`으로 $X에 쓴다.
GO는 $X에 PC+4를 쓰고 $Y+$Z(또는 $Y+Z)로 방향을 바꾼다. 주소 덧셈은 64비트 modulo 연산이며
산술 예외를 일으키지 않는다. 접근할 수 없는 목표는 그 주소의 페치 오류로 보고한다.

GET/PUT/PUTI는 `special_get_en`/`special_put_en`으로 특수 레지스터 버스를 제어한다.
GET은 POST에서 읽기 버스 값을 WB로 넘기고, PUT은 PRE가 고른 $Z 또는 0 확장한 Z 바이트를 버스에 구동한다.
rA의 V/D 이벤트 및 enable 비트는 GET/PUT 경로와 ALU 경로에서 같은 저장 상태를 사용한다.
