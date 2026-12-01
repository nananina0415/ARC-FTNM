#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "lang.h"
#include "platform/pixel_display.h"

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

static char *language_path(void)
{
    char *directory = rogue_user_data_path();
    if (!directory)
        return NULL;
    char *path = NULL;
    SDL_asprintf(&path, "%slanguage", directory);
    SDL_free(directory);
    return path;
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

    char *path = language_path();
    if (!path)
        return;
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    SDL_free(path);
    if (file) {
        char code[2];
        if (SDL_ReadIO(file, code, sizeof code) == sizeof code &&
            memcmp(code, lang_code(LANG_EN), sizeof code) == 0)
            current_language = LANG_EN;
        SDL_CloseIO(file);
    }
}

bool lang_set(RogueLanguage language)
{
    current_language = language;
    if (getenv("ROGUE_REPLAY_DIRECTORY"))
        return true;

    char *path = language_path();
    if (!path)
        return false;
    const char *code = lang_code(language);
    bool saved = SDL_SaveFile(path, code, strlen(code));
    SDL_free(path);
    return saved;
}
