#ifndef ROGUE_NNIX_STDLIB_H
#define ROGUE_NNIX_STDLIB_H
#include_next <stdlib.h>
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
void *calloc(size_t count, size_t size);
long strtol(const char *text, char **end, int base);
static inline int atoi(const char *text) { return (int)strtol(text, NULL, 10); }
#endif
