#ifndef ROGUE_NNIX_CTYPE_H
#define ROGUE_NNIX_CTYPE_H
static inline int islower(int ch) { return ch >= 'a' && ch <= 'z'; }
static inline int isupper(int ch) { return ch >= 'A' && ch <= 'Z'; }
static inline int isalpha(int ch) { return islower(ch) || isupper(ch); }
static inline int isdigit(int ch) { return ch >= '0' && ch <= '9'; }
static inline int isprint(int ch) { return ch >= ' ' && ch <= '~'; }
static inline int isspace(int ch) { return ch == ' ' || (ch >= '\t' && ch <= '\r'); }
static inline int tolower(int ch) { return isupper(ch) ? ch + ('a' - 'A') : ch; }
static inline int toupper(int ch) { return islower(ch) ? ch - ('a' - 'A') : ch; }
static inline int toascii(int ch) { return ch & 0x7f; }
#endif
