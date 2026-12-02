#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fs.h"
#include "sys.h"

void *calloc(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return NULL;
    size_t bytes = count * size;
    void *data = malloc(bytes ? bytes : 1);
    if (data)
        memset(data, 0, bytes);
    return data;
}

static unsigned digit_value(int ch)
{
    if (isdigit(ch))
        return ch - '0';
    ch = tolower(ch);
    return ch >= 'a' && ch <= 'f' ? (unsigned)(ch - 'a' + 10) : 16;
}

static const char *parse_number(const char *text, unsigned base, unsigned long *result, bool *negative)
{
    while (isspace(*text))
        ++text;
    *negative = *text == '-';
    if (*text == '-' || *text == '+')
        ++text;
    if (base == 16 && text[0] == '0' && tolower(text[1]) == 'x' && digit_value(text[2]) < 16)
        text += 2;
    const char *start = text;
    unsigned long value = 0;
    unsigned digit;
    while ((digit = digit_value(*text)) < base) {
        value = value > (ULONG_MAX - digit) / base ? ULONG_MAX : value * base + digit;
        ++text;
    }
    *result = value;
    return text != start ? text : NULL;
}

long strtol(const char *text, char **end, int base)
{
    unsigned long value;
    bool negative;
    const char *stop = parse_number(text, base, &value, &negative);
    if (end)
        *end = (char *)(stop ? stop : text);
    if (negative)
        return value >= (unsigned long)LONG_MAX + 1 ? LONG_MIN : -(long)value;
    return value > LONG_MAX ? LONG_MAX : (long)value;
}

int fflush(FILE *file)
{
    if (!file || file->handle < 3)
        return 0;
    return f_sync(&file_table[file->handle].fil) == FR_OK ? 0 : EOF;
}

int ferror(FILE *file)
{
    return file && file->handle >= 3 ? f_error(&file_table[file->handle].fil) : 0;
}

int fputc(int value, FILE *file)
{
    unsigned char byte = (unsigned char)value;
    return fwrite(&byte, 1, 1, file) == 1 ? byte : EOF;
}

int fputs(const char *text, FILE *file)
{
    size_t length = strlen(text);
    return fwrite(text, 1, length, file) == length ? 0 : EOF;
}

int puts(const char *text)
{
    return fputs(text, stdout) == EOF ? EOF : fputc('\n', stdout);
}

int sscanf(const char *text, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const char *start = text;
    int fields = 0;
    while (*format) {
        if (isspace(*format)) {
            ++format;
            while (isspace(*text))
                ++text;
            continue;
        }
        if (*format != '%') {
            if (*format++ != *text)
                break;
            ++text;
            continue;
        }
        ++format;
        bool short_value = *format == 'h';
        int longs = 0;
        if (short_value)
            ++format;
        while (*format == 'l') {
            ++longs;
            ++format;
        }
        char spec = *format++;
        if (spec == 'n') {
            *va_arg(args, int *) = (int)(text - start);
            continue;
        }
        if (spec != 'u' && spec != 'd' && spec != 'x')
            break;
        unsigned long value;
        bool negative;
        const char *stop = parse_number(text, spec == 'x' ? 16 : 10, &value, &negative);
        if (!stop)
            break;
        text = stop;
        if (negative)
            value = 0UL - value;
        if (spec == 'd')
            *va_arg(args, int *) = (int)value;
        else if (short_value)
            *va_arg(args, unsigned short *) = (unsigned short)value;
        else if (longs == 2)
            *va_arg(args, unsigned long long *) = value;
        else if (longs == 1)
            *va_arg(args, unsigned long *) = value;
        else
            *va_arg(args, unsigned int *) = (unsigned int)value;
        ++fields;
    }
    va_end(args);
    return fields;
}

struct output {
    char *text;
    size_t capacity, used;
};

static void emit(struct output *out, char ch)
{
    if (out->capacity && out->used < out->capacity - 1)
        out->text[out->used] = ch;
    ++out->used;
}

static void emit_padding(struct output *out, int count, char ch)
{
    while (count-- > 0)
        emit(out, ch);
}

static int format_integer(char *text, unsigned long long value, unsigned base, bool upper)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char reversed[32];
    int count = 0;
    do {
        reversed[count++] = digits[value % base];
        value /= base;
    } while (value);
    for (int i = 0; i < count; ++i)
        text[i] = reversed[count - i - 1];
    return count;
}

int rogue_vsnprintf(char *text, size_t size, const char *format, va_list args)
{
    struct output out = {text, size, 0};
    while (*format) {
        if (*format != '%') {
            emit(&out, *format++);
            continue;
        }
        ++format;
        bool left = false, plus = false, zero = false, space = false;
        while (*format == '-' || *format == '+' || *format == '0' || *format == ' ') {
            left |= *format == '-';
            plus |= *format == '+';
            zero |= *format == '0';
            space |= *format++ == ' ';
        }
        int width = 0, precision = -1;
        while (isdigit(*format))
            width = width * 10 + *format++ - '0';
        if (*format == '.') {
            ++format;
            precision = 0;
            while (isdigit(*format))
                precision = precision * 10 + *format++ - '0';
        }
        int longs = 0;
        bool size_value = *format == 'z';
        if (size_value)
            ++format;
        while (*format == 'l' || *format == 'h')
            longs += *format++ == 'l';
        char spec = *format;
        if (!spec)
            break;
        ++format;

        char storage[32], sign = 0;
        const char *item = storage;
        int length = 0;
        if (spec == 's') {
            item = va_arg(args, const char *);
            if (!item)
                item = "(null)";
            length = (int)strlen(item);
            if (precision >= 0 && precision < length)
                length = precision;
        } else if (spec == '%' || spec == 'c') {
            storage[0] = spec == '%' ? '%' : (char)va_arg(args, int);
            length = 1;
        } else if (spec == 'd' || spec == 'i' || spec == 'u' || spec == 'x' || spec == 'X') {
            unsigned long long value;
            if (spec == 'd' || spec == 'i') {
                long long number = longs == 2 ? va_arg(args, long long) : longs == 1 ?
                                   va_arg(args, long) : va_arg(args, int);
                sign = number < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
                value = number < 0 ? 0ULL - (unsigned long long)number : (unsigned long long)number;
            } else {
                value = size_value ? va_arg(args, size_t) : longs == 2 ? va_arg(args, unsigned long long) :
                        longs == 1 ? va_arg(args, unsigned long) : va_arg(args, unsigned int);
            }
            length = format_integer(storage, value, spec == 'x' || spec == 'X' ? 16 : 10, spec == 'X');
        } else {
            continue;
        }

        int padding = width - length - (sign != 0);
        if (!left && !zero)
            emit_padding(&out, padding, ' ');
        if (sign)
            emit(&out, sign);
        if (!left && zero)
            emit_padding(&out, padding, '0');
        for (int i = 0; i < length; ++i)
            emit(&out, item[i]);
        if (left)
            emit_padding(&out, padding, ' ');
    }
    if (size)
        text[out.used < size ? out.used : size - 1] = '\0';
    return (int)out.used;
}

int snprintf(char *text, size_t size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int length = rogue_vsnprintf(text, size, format, args);
    va_end(args);
    return length;
}

int rogue_sprintf(char *text, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int length = rogue_vsnprintf(text, SIZE_MAX, format, args);
    va_end(args);
    return length;
}

static int days_in_month(int year, int month)
{
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return days[month] + (month == 1 && leap);
}

time_t nnix_calendar_time(int year, int month, int day, int hour, int minute, int second)
{
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > days_in_month(year, month - 1))
        return 0;
    long days = day - 1;
    for (int y = 1970; y < year; ++y)
        days += 337 + days_in_month(y, 1);
    for (int m = 0; m < month - 1; ++m)
        days += days_in_month(year, m);
    return ((days * 24 + hour) * 60 + minute) * 60 + second;
}

time_t time(time_t *result)
{
    int seconds = 0, microseconds = 0;
    sys_gettime(&seconds, &microseconds);
    if (result)
        *result = (time_t)(uint32_t)seconds;
    return (time_t)(uint32_t)seconds;
}

struct tm *localtime(const time_t *result)
{
    static struct tm date;
    long seconds = *result;
    if (seconds < 0)
        return NULL;
    long days = seconds / 86400;
    int year = 1970;
    while (days >= 337 + days_in_month(year, 1))
        days -= 337 + days_in_month(year++, 1);
    int month = 0;
    while (days >= days_in_month(year, month))
        days -= days_in_month(year, month++);
    date = (struct tm){
        .tm_year = year - 1900, .tm_mon = month, .tm_mday = (int)days + 1,
        .tm_hour = (int)(seconds / 3600 % 24), .tm_min = (int)(seconds / 60 % 60),
        .tm_sec = (int)(seconds % 60)
    };
    return &date;
}

size_t strftime(char *text, size_t size, const char *format, const struct tm *date)
{
    if (strcmp(format, "%Y-%m-%d %H:%M:%S") != 0)
        return 0;
    int length = snprintf(text, size, "%04d-%02d-%02d %02d:%02d:%02d",
                          date->tm_year + 1900, date->tm_mon + 1, date->tm_mday,
                          date->tm_hour, date->tm_min, date->tm_sec);
    return length >= 0 && (size_t)length < size ? (size_t)length : 0;
}
