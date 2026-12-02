#ifndef ROGUE_NNIX_TIME_H
#define ROGUE_NNIX_TIME_H
#include <stddef.h>
typedef long time_t;
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year; };
time_t time(time_t *result);
struct tm *localtime(const time_t *result);
size_t strftime(char *text, size_t size, const char *format, const struct tm *date);
#endif
