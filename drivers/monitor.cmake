# 화면을 맞출 모니터. 비워 두면 모니터 보정 없이 빌드한다.
#   -DMONITOR=dell-1708fp  → drivers/monitor-dell-1708fp/spec.h
# 값이 있으면 MONITOR_SPEC에 spec.h 절대 경로를 둔다.
set(MONITOR "" CACHE STRING "화면을 맞출 모니터 (drivers/monitor-<이름>/spec.h)")

if(MONITOR)
    set(MONITOR_SPEC ${CMAKE_CURRENT_LIST_DIR}/monitor-${MONITOR}/spec.h)
    if(NOT EXISTS ${MONITOR_SPEC})
        message(FATAL_ERROR "모니터 스펙이 없다: ${MONITOR_SPEC}")
    endif()
else()
    unset(MONITOR_SPEC)
endif()
