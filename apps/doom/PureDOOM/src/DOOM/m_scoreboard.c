#ifdef DOOM_SCOREBOARD

#include "m_scoreboard.h"
#include "doomdef.h"
#include "doomstat.h"
#include "dstrings.h"
#include "m_menu.h"
#include "v_text.h"
#include "v_video.h"

enum
{
    SCOREBOARD_TOP = 75,
    SCORE_LEVELS = 36,
    SCORE_SKILLS = 5,
    SCORE_GROUPS = SCORE_LEVELS * SCORE_SKILLS,
    SCORE_ROWS = 5,
    SCORE_NAME_CAPACITY = 13,
    SCORE_HEADER_SIZE = 16,
    SCORE_RECORD_SIZE = 4 + SCORE_NAME_CAPACITY,
    SCORE_FILE_SIZE = SCORE_HEADER_SIZE + SCORE_GROUPS * SCORE_ROWS * SCORE_RECORD_SIZE
};

static unsigned char scoreboard[SCORE_FILE_SIZE];
static unsigned char next_scoreboard[SCORE_FILE_SIZE];
static char score_path[1060];
static int score_path_suffix;
static int score_bank = -1;
static int displayed_group;
static int pending_group;
static int pending_rank;
static int pending_ticks;
static doom_char_t score_name[SCORE_NAME_CAPACITY];
static int score_name_length;
static doom_boolean entering_score_name;
static doom_boolean score_write_failed;

static unsigned int SB_ReadNumber(const unsigned char* bytes)
{
    return (unsigned int)bytes[0] | (unsigned int)bytes[1] << 8 |
           (unsigned int)bytes[2] << 16 | (unsigned int)bytes[3] << 24;
}

static void SB_WriteNumber(unsigned char* bytes, unsigned int value)
{
    for (int i = 0; i < 4; ++i)
        bytes[i] = (unsigned char)(value >> (8 * i));
}

static unsigned int SB_Checksum(const unsigned char* bytes)
{
    unsigned int hash = 2166136261U;
    for (int i = 0; i < SCORE_FILE_SIZE; ++i)
        if (i < 12 || i >= SCORE_HEADER_SIZE)
            hash = (hash ^ bytes[i]) * 16777619U;
    return hash;
}

static unsigned char* SB_Record(unsigned char* data, int group, int row)
{
    return data + SCORE_HEADER_SIZE + (group * SCORE_ROWS + row) * SCORE_RECORD_SIZE;
}

static unsigned int SB_HashWads(char* const* wad_paths)
{
    unsigned int hash = 2166136261U;

    for (int i = 0; wad_paths[i]; ++i)
    {
        const char* name = wad_paths[i];
        for (const char* cursor = name; *cursor; ++cursor)
            if (*cursor == '/' || *cursor == '\\')
                name = cursor + 1;

        // WAD를 다른 폴더로 옮겨도 같은 기록 파일을 읽는다.
        while (*name)
            hash = (hash ^ (unsigned char)doom_toupper(*name++)) * 16777619U;
        hash = (hash ^ '/') * 16777619U;
    }
    return hash;
}

void SB_Init(const char* config, char* const* wad_paths)
{
    static const char hex[] = "0123456789abcdef";
    unsigned int wad_hash = SB_HashWads(wad_paths);
    int length = doom_strlen(config);
    entering_score_name = false;
    score_write_failed = false;
    score_bank = -1;
    score_path_suffix = 0;
    doom_memset(scoreboard, 0, sizeof(scoreboard));
    doom_memcpy(scoreboard, "DSC1", 4);
    displayed_group = sk_medium * SCORE_LEVELS;
    SB_WriteNumber(scoreboard + 8, displayed_group);

    if (length + sizeof(".00000000.scores0") > sizeof(score_path))
        return;

    doom_strcpy(score_path, config);
    score_path[length++] = '.';
    for (int shift = 28; shift >= 0; shift -= 4)
        score_path[length++] = hex[(wad_hash >> shift) & 15];
    doom_strcpy(score_path + length, ".scores0");
    score_path_suffix = length + (int)sizeof(".scores0") - 2;

    for (int bank = 0; bank < 2; ++bank)
    {
        score_path[score_path_suffix] = '0' + bank;
        void* file = doom_open(score_path, "rb");
        if (!file)
            continue;
        int size = doom_read(file, next_scoreboard, sizeof(next_scoreboard));
        doom_close(file);
        if (size != sizeof(next_scoreboard) ||
            next_scoreboard[0] != 'D' || next_scoreboard[1] != 'S' ||
            next_scoreboard[2] != 'C' || next_scoreboard[3] != '1' ||
            SB_ReadNumber(next_scoreboard + 8) >= SCORE_GROUPS ||
            SB_ReadNumber(next_scoreboard + 12) != SB_Checksum(next_scoreboard))
            continue;

        unsigned int delta = SB_ReadNumber(next_scoreboard + 4) -
                             SB_ReadNumber(scoreboard + 4);
        if (score_bank < 0 || (delta && delta < 0x80000000U))
        {
            doom_memcpy(scoreboard, next_scoreboard, sizeof(scoreboard));
            score_bank = bank;
        }
    }
    displayed_group = SB_ReadNumber(scoreboard + 8);
}

void SB_OfferRecord(int episode, int map, skill_t skill, int ticks)
{
    int level = gamemode == commercial ? map - 1 : (episode - 1) * 9 + map - 1;
    if (!score_path_suffix || ticks <= 0 || (unsigned)skill >= SCORE_SKILLS ||
        (unsigned)level >= SCORE_LEVELS)
        return;

    int group = skill * SCORE_LEVELS + level;
    for (int rank = 0; rank < SCORE_ROWS; ++rank)
    {
        unsigned int saved_ticks = SB_ReadNumber(SB_Record(scoreboard, group, rank));
        if (!saved_ticks || (unsigned int)ticks < saved_ticks)
        {
            pending_group = group;
            pending_rank = rank;
            pending_ticks = ticks;
            entering_score_name = true;
            score_name[0] = 0;
            score_name_length = 0;
            score_write_failed = false;
            return;
        }
    }
}

doom_boolean SB_EnteringName(void)
{
    return entering_score_name;
}

const doom_char_t* SB_Name(void)
{
    return score_name;
}

static doom_boolean SB_CheckWrittenFile(void)
{
    unsigned char chunk[512];
    void* file = doom_open(score_path, "rb");
    if (!file)
        return false;

    for (int offset = 0; offset < SCORE_FILE_SIZE; offset += sizeof(chunk))
    {
        int count = SCORE_FILE_SIZE - offset;
        if (count > sizeof(chunk))
            count = sizeof(chunk);
        if (doom_read(file, chunk, count) != count)
        {
            doom_close(file);
            return false;
        }
        for (int i = 0; i < count; ++i)
            if (chunk[i] != next_scoreboard[offset + i])
            {
                doom_close(file);
                return false;
            }
    }
    doom_close(file);
    return true;
}

static doom_boolean SB_Save(void)
{
    doom_memcpy(next_scoreboard, scoreboard, sizeof(next_scoreboard));
    for (int row = SCORE_ROWS - 1; row > pending_rank; --row)
        doom_memcpy(SB_Record(next_scoreboard, pending_group, row),
                    SB_Record(next_scoreboard, pending_group, row - 1), SCORE_RECORD_SIZE);

    unsigned char* record = SB_Record(next_scoreboard, pending_group, pending_rank);
    doom_memset(record, 0, SCORE_RECORD_SIZE);
    SB_WriteNumber(record, pending_ticks);
    for (int i = 0; i < score_name_length; ++i)
        record[4 + i] = (unsigned char)score_name[i];
    SB_WriteNumber(next_scoreboard + 4, SB_ReadNumber(scoreboard + 4) + 1);
    SB_WriteNumber(next_scoreboard + 8, pending_group);
    SB_WriteNumber(next_scoreboard + 12, SB_Checksum(next_scoreboard));

    // 직전 기록 파일을 남겨 두어 전원 차단이나 쓰기 실패 후 다시 읽을 수 있다.
    int bank = score_bank == 0 ? 1 : 0;
    score_path[score_path_suffix] = '0' + bank;
    void* file = doom_open(score_path, "wb");
    if (!file)
        return false;
    int written = doom_write(file, next_scoreboard, sizeof(next_scoreboard));
    doom_close(file);
    if (written != sizeof(next_scoreboard) || !SB_CheckWrittenFile())
        return false;

    doom_memcpy(scoreboard, next_scoreboard, sizeof(scoreboard));
    score_bank = bank;
    displayed_group = pending_group;
    return true;
}

doom_boolean SB_NameKey(int key)
{
    switch (key)
    {
        case KEY_ESCAPE:
            entering_score_name = false;
            break;
        case KEY_BACKSPACE:
            if (score_name_length)
                score_name[--score_name_length] = 0;
            score_write_failed = false;
            break;
        case KEY_ENTER:
        {
            const doom_char_t* text = score_name;
            while (*text == ' ')
                ++text;
            if (*text)
            {
                score_write_failed = !SB_Save();
                entering_score_name = score_write_failed;
            }
            break;
        }
        default:
            if (key >= 'a' && key <= 'z')
                key = doom_toupper(key);
            if (score_name_length < SCORE_NAME_CAPACITY - 1 &&
                ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9') ||
                 key == ' ' || key == '-' || key == '_'))
            {
                score_name[score_name_length++] = key;
                score_name[score_name_length] = 0;
                score_write_failed = false;
            }
            break;
    }
    return true;
}

static void SB_AppendNumber(doom_char_t* text, int size, int value)
{
    D_AppendAscii(text, size, doom_itoa(value, 10));
}

static void SB_FormatCategory(doom_char_t* text, int size, int group)
{
    static const doom_text_id_t skills[SCORE_SKILLS] = {
        TXT_MENU_M_JKILL, TXT_MENU_M_ROUGH, TXT_MENU_M_HURT, TXT_MENU_M_ULTRA, TXT_MENU_M_NMARE
    };
    int level = group % SCORE_LEVELS;
    if (gamemode == commercial)
    {
        D_CopyText(text, size, DOOM_TEXT("MAP"));
        if (level < 9)
            D_AppendText(text, size, DOOM_TEXT("0"));
        SB_AppendNumber(text, size, level + 1);
    }
    else
    {
        D_CopyText(text, size, DOOM_TEXT("E"));
        SB_AppendNumber(text, size, level / 9 + 1);
        D_AppendText(text, size, DOOM_TEXT("M"));
        SB_AppendNumber(text, size, level % 9 + 1);
    }
    D_AppendText(text, size, DOOM_TEXT(" / "));
    D_AppendText(text, size, D_Text(skills[group / SCORE_LEVELS]));
}

static void SB_FormatTime(doom_char_t* text, int size, unsigned int ticks)
{
    int seconds = ticks / TICRATE;
    int fractional = (ticks % TICRATE) * 100 / TICRATE;
    D_CopyAscii(text, size, doom_itoa(seconds / 60, 10));
    D_AppendText(text, size, seconds % 60 < 10 ? DOOM_TEXT(":0") : DOOM_TEXT(":"));
    SB_AppendNumber(text, size, seconds % 60);
    D_AppendText(text, size, fractional < 10 ? DOOM_TEXT(".0") : DOOM_TEXT("."));
    SB_AppendNumber(text, size, fractional);
}

void SB_CycleGroup(int step)
{
    int group = displayed_group;
    do
    {
        group = (group + step + SCORE_GROUPS) % SCORE_GROUPS;
        if (SB_ReadNumber(SB_Record(scoreboard, group, 0)))
        {
            displayed_group = group;
            return;
        }
    } while (group != displayed_group);
}

void SB_DrawBoard(void)
{
    doom_char_t line[64];
    int group = displayed_group;

    V_DarkenScreen(SCOREBOARD_TOP);
    M_WriteText(36, 80, D_Text(TXT_SCOREBOARD_TITLE));
    M_WriteText(36, 186, D_Text(TXT_SCOREBOARD_OPEN_MENU));

    if (!SB_ReadNumber(SB_Record(scoreboard, group, 0)))
    {
        const doom_char_t* message = D_Text(TXT_SCOREBOARD_EMPTY);
        M_WriteText((SCREENWIDTH - M_StringWidth(message)) / 2, 128, message);
        return;
    }

    SB_FormatCategory(line, DOOM_TEXT_CAPACITY(line), group);
    M_WriteText(36, 93, line);
    M_WriteText(67, 107, D_Text(TXT_SCOREBOARD_NAME));
    M_WriteText(224, 107, D_Text(TXT_SCOREBOARD_TIME));

    for (int row = 0; row < SCORE_ROWS; ++row)
    {
        unsigned char* record = SB_Record(scoreboard, group, row);
        unsigned int ticks = SB_ReadNumber(record);
        if (!ticks)
            break;
        int y = 120 + row * 12;
        D_CopyAscii(line, DOOM_TEXT_CAPACITY(line), doom_itoa(row + 1, 10));
        M_WriteText(36, y, line);
        D_CopyAscii(line, SCORE_NAME_CAPACITY, (const char*)record + 4);
        M_WriteText(67, y, line);
        SB_FormatTime(line, DOOM_TEXT_CAPACITY(line), ticks);
        M_WriteText(224, y, line);
    }
}

void SB_DrawName(void)
{
    doom_char_t title[64];
    doom_char_t line[64];
    SB_FormatTime(line, DOOM_TEXT_CAPACITY(line), pending_ticks);
    D_CopyText(title, DOOM_TEXT_CAPACITY(title), D_Text(TXT_SCOREBOARD_NEW));
    D_AppendText(title, DOOM_TEXT_CAPACITY(title), DOOM_TEXT("  "));
    D_AppendText(title, DOOM_TEXT_CAPACITY(title), line);
    M_WriteText(36, 30, title);

    SB_FormatCategory(line, DOOM_TEXT_CAPACITY(line), pending_group);
    M_WriteText(36, 49, line);
    M_WriteText(36, 76, D_Text(TXT_SCOREBOARD_NAME));
    D_CopyText(line, DOOM_TEXT_CAPACITY(line), score_name);
    D_AppendText(line, DOOM_TEXT_CAPACITY(line), DOOM_TEXT("_"));
    M_WriteText(36, 95, line);
    M_WriteText(36, 130, D_Text(TXT_SCOREBOARD_NAME_KEYS));
    SB_DrawError();
}

void SB_DrawError(void)
{
    if (score_write_failed)
        M_WriteText(36, 188, D_Text(TXT_SCOREBOARD_WRITE_FAILED));
}

#endif
