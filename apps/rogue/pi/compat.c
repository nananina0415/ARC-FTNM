// 라즈베리 파이 네이티브 빌드(nnix-on-pi)용 mmix/compat.c 자리. C 라이브러리는 musl이 제공하므로
// mmix/platform.c가 쓰는 달력 변환만 둔다. FAT 날짜·시각(nnix-on-pi 런타임은 현지 시각으로 채운다)을 time_t로 바꾼다.

#include <time.h>

time_t nnix_calendar_time(int year, int month, int day, int hour, int minute, int second)
{
    struct tm date = {
        .tm_year = year - 1900, .tm_mon = month - 1, .tm_mday = day,
        .tm_hour = hour, .tm_min = minute, .tm_sec = second, .tm_isdst = -1,
    };
    time_t t = mktime(&date);
    return t < 0 ? 0 : t;
}
