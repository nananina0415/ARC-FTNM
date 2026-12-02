#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lang.h"
#include "platform/storage.h"

static const char *const strings[TXT_COUNT][LANG_COUNT] = {
#define ROGUE_STRING(id, ko, en) [TXT_##id] = {[LANG_KO] = ko, [LANG_EN] = en},
#define ROGUE_MATERIAL ROGUE_STRING
#include "strings.def"
#undef ROGUE_MATERIAL
#undef ROGUE_STRING
};

static const RogueText materials[] = {
#define ROGUE_STRING(id, ko, en)
#define ROGUE_MATERIAL(id, ko, en) TXT_##id,
#include "strings.def"
#undef ROGUE_MATERIAL
#undef ROGUE_STRING
};

static RogueLanguage current_language = LANG_KO;
static const char *const language_codes[LANG_COUNT] = {"ko", "en"};

const char *lang_text(RogueText text)
{
    return lang_text_for(text, current_language);
}

const char *lang_text_for(RogueText text, RogueLanguage language)
{
    return strings[text][language];
}

const char *lang_material(const char *standard_name)
{
    if (!standard_name)
        return "";
    if (current_language != LANG_EN)
        for (size_t i = 0; i < sizeof materials / sizeof *materials; ++i)
            if (strcmp(standard_name, strings[materials[i]][LANG_EN]) == 0)
                return lang_text(materials[i]);
    return standard_name;
}

RogueLanguage lang_current(void)
{
    return current_language;
}

const char *lang_code(RogueLanguage language)
{
    return language_codes[language];
}

static bool language_path(char *path, size_t size)
{
    char directory[1024];
    if (!rogue_user_data_path(directory, sizeof directory))
        return false;
    int length = snprintf(path, size, "%slanguage", directory);
    return length >= 0 && (size_t)length < size;
}

void lang_init(void)
{
    const char *requested = getenv("ROGUE_LANG");
    if (requested) {
        for (int i = 0; i < LANG_COUNT; ++i) {
            if (strcmp(requested, lang_code(i)) == 0) {
                current_language = i;
                return;
            }
        }
    }
    if (getenv("ROGUE_REPLAY_DIRECTORY"))
        return;

    char path[1024];
    if (!language_path(path, sizeof path))
        return;
    FILE *file = md_open_utf8_file(path, "rb");
    if (file) {
        char code[2];
        if (fread(code, 1, sizeof code, file) == sizeof code &&
            memcmp(code, lang_code(LANG_EN), sizeof code) == 0)
            current_language = LANG_EN;
        fclose(file);
    }
}

bool lang_set(RogueLanguage language)
{
    current_language = language;
    if (getenv("ROGUE_REPLAY_DIRECTORY"))
        return true;

    char path[1024];
    if (!language_path(path, sizeof path))
        return false;
    FILE *file = md_open_utf8_file(path, "wb");
    if (!file)
        return false;
    const char *code = lang_code(language);
    size_t size = strlen(code);
    bool saved = fwrite(code, 1, size, file) == size;
    return fclose(file) == 0 && saved;
}
