#ifndef ROGUE_LANG_H
#define ROGUE_LANG_H

#include <stdbool.h>

typedef enum {
    LANG_KO,
    LANG_EN,
    LANG_COUNT
} RogueLanguage;

typedef enum {
    TXT_NONE,
#define ROGUE_STRING(id, ko, en) TXT_##id,
#define ROGUE_MATERIAL ROGUE_STRING
#include "strings.def"
#undef ROGUE_MATERIAL
#undef ROGUE_STRING
    TXT_COUNT
} RogueText;

const char *lang_text(RogueText text);
const char *lang_text_for(RogueText text, RogueLanguage language);
const char *lang_material(const char *standard_name);
void lang_init(void);
RogueLanguage lang_current(void);
const char *lang_code(RogueLanguage language);
bool lang_set(RogueLanguage language);

#endif
