#ifndef ROGUE_NNIX_STDIO_H
#define ROGUE_NNIX_STDIO_H
#include_next <stdio.h>
#define BUFSIZ 512
int fflush(FILE *file);
int ferror(FILE *file);
int fputc(int value, FILE *file);
int fputs(const char *text, FILE *file);
int puts(const char *text);
int sscanf(const char *text, const char *format, ...);
int rogue_vsnprintf(char *text, size_t size, const char *format, va_list args);
int snprintf(char *text, size_t size, const char *format, ...);
int rogue_sprintf(char *text, const char *format, ...);
static inline int putc(int value, FILE *file) { return fputc(value, file); }
static inline int putchar(int value) { return fputc(value, stdout); }
static inline void rewind(FILE *file) { fseek(file, 0, SEEK_SET); }
static inline void setbuf(FILE *file, char *buffer) { (void)file; (void)buffer; }
#define vsnprintf rogue_vsnprintf
#define sprintf rogue_sprintf
#endif
