# 저장소 작업 지침

## 커밋 규칙

커밋은 폴더를 기준으로 나눈다. 한 커밋에는 아래 단위 하나의 변경만 넣는다.

- 다른 저장소에서 온 폴더는 그 폴더의 변경만 따로 커밋한다.
  - `apps/doom/PureDOOM`: PureDOOM-NoFloat 포크(Git subtree). 포크에는 이 폴더의 커밋을 subtree push로 반영한다.
  - 서브모듈(`mmix-fpga/third_party/*`, `apps/doom/PureDOOM/thirdparty/SDL` 등)은 각 저장소에서 커밋한다.
- 앱 폴더(`apps/<앱>`)의 변경은 앱마다 따로 커밋한다.
  - `apps/doom`(둠 포트)은 하나의 앱이다. 그 안의 `apps/doom/PureDOOM`은 다른 저장소이므로 둠 포트와도 따로 커밋한다.
- 앱 폴더 밖의 파일(`nnix-os`, `drivers`, `mmix-fpga`, `tools`, 최상위 `README.md`, `.gitmodules` 등)은 앱 커밋에 넣지 않는다.
- 한 작업이 여러 단위에 걸치면 단위마다 커밋을 나누고, 다른 단위가 기대는 쪽을 먼저 커밋한다. 예: 앱이 커널·드라이버의 새 기능을 쓰면 커널·드라이버 커밋 다음에 앱 커밋을 둔다.
