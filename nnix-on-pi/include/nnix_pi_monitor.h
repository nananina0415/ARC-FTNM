#ifndef NNIX_PI_MONITOR_H
#define NNIX_PI_MONITOR_H

// 파이에 연결한 모니터의 스펙(drivers/monitor-<이름>/spec.h). FPGA 보드와 같은 모니터(Dell 1708FP)를 쓴다.
// 파이 빌드의 C 소스는 모두 이 헤더를 강제 포함하므로(cmake/nnix_pi.cmake, 타이세이는 pi/platform.c가 직접 포함),
// device/letterbox.h의 LETTERBOX_*가 이 모니터의 레터박스가 된다. 4:3 모니터를 쓰면 아래 include를 지운다.
#include "../../drivers/monitor-dell-1708fp/spec.h"

#endif
