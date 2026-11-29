#ifdef DOOM_SCOREBOARD

#include "m_scoreboard.h"
#include "doom_config.h"
#include "doomdef.h"
#include "doomstat.h"
#include "dstrings.h"
#include "m_menu.h"
#include "p_setup.h"
#include "v_text.h"
#include "v_video.h"
#include "w_wad.h"

enum
{
    SCOREBOARD_TOP = 75,
    SCORE_LEVELS = 36,
    SCORE_ROWS = 10,
    SCORE_VISIBLE_ROWS = 5,
    SCORE_FALLBACK_PAR_SECONDS = 120,
    SCORE_MILLISECONDS_PER_SECOND = 1000,
    SCORE_ACHIEVEMENT_POINTS = 10000,
    SCORE_HEADER_SIZE = 16,
    SCORE_HASH_DIGITS = 8,
    SCORE_POINTS_OFFSET = 4,
    SCORE_SKILL_OFFSET = 8,
    SCORE_NAME_OFFSET = 9,
    SCORE_ASCII_RECORD_SIZE = SCORE_NAME_OFFSET + SCORE_NAME_CAPACITY,
    SCORE_ASCII_FILE_SIZE = SCORE_HEADER_SIZE + SCORE_LEVELS * SCORE_ROWS * SCORE_ASCII_RECORD_SIZE,
    SCORE_RECORD_SIZE = SCORE_NAME_OFFSET + 2 * SCORE_NAME_CAPACITY,
    SCORE_FILE_SIZE = SCORE_HEADER_SIZE + SCORE_LEVELS * SCORE_ROWS * SCORE_RECORD_SIZE
};

static const char score_extension[] = ".points0";
static unsigned char scoreboard[SCORE_FILE_SIZE];
static unsigned char next_scoreboard[SCORE_FILE_SIZE];
static doom_boolean available_maps[SCORE_LEVELS];
static char score_path[1088];
static int score_path_suffix;
static int score_bank = -1;
static int displayed_map;
static int first_visible_row;
static int pending_map;
static int pending_rank;
static int pending_ticks;
static unsigned int pending_points;
static skill_t pending_skill;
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

static unsigned int SB_Checksum(const unsigned char* bytes, int size)
{
    unsigned int hash = 2166136261U;
    for (int i = 0; i < size; ++i)
        if (i < 12 || i >= SCORE_HEADER_SIZE)
            hash = (hash ^ bytes[i]) * 16777619U;
    return hash;
}

static unsigned char* SB_Record(unsigned char* data, int map_index, int row)
{
    return data + SCORE_HEADER_SIZE + (map_index * SCORE_ROWS + row) * SCORE_RECORD_SIZE;
}

static void SB_ImportAscii(void)
{
    doom_memcpy(scoreboard, next_scoreboard, SCORE_HEADER_SIZE);
    scoreboard[3] = '3';
    for (int i = 0; i < SCORE_LEVELS * SCORE_ROWS; ++i)
    {
        const unsigned char* source = next_scoreboard + SCORE_HEADER_SIZE + i * SCORE_ASCII_RECORD_SIZE;
        unsigned char* record = scoreboard + SCORE_HEADER_SIZE + i * SCORE_RECORD_SIZE;
        doom_char_t name[SCORE_NAME_CAPACITY];
        doom_memcpy(record, source, SCORE_NAME_OFFSET);
        D_CopyAscii(name, SCORE_NAME_CAPACITY, (const char*)source + SCORE_NAME_OFFSET);
        D_WriteTextLE(record + SCORE_NAME_OFFSET, SCORE_NAME_CAPACITY, name);
    }
}

static const char* SB_BaseName(const char* path)
{
    const char* name = path;
    for (const char* cursor = path; *cursor; ++cursor)
        if (*cursor == '/' || *cursor == '\\')
            name = cursor + 1;
    return name;
}

static unsigned int SB_HashWads(char* const* wad_paths)
{
    unsigned int hash = 2166136261U;

    for (int i = 0; wad_paths[i]; ++i)
    {
        const char* name = SB_BaseName(wad_paths[i]);

        // WAD를 다른 폴더로 옮겨도 같은 기록 파일을 읽는다.
        while (*name)
            hash = (hash ^ (unsigned char)doom_toupper(*name++)) * 16777619U;
        hash = (hash ^ '/') * 16777619U;
    }
    return hash;
}

static int SB_VersionedPath(const char* config, const char* suffix)
{
    const char* profile = SB_BaseName(config);
    if (profile == config && config[0] && config[1] == ':')
        profile += 2;
    int directory_length = (int)(profile - config);
    if (directory_length == 2 && config[0] == '.')
        directory_length = 0;

    char prefix[32] = "doom-";
    doom_concat(prefix, doom_itoa(VERSION / 100, 10));
    doom_concat(prefix, ".");
    if (VERSION % 100 < 10)
        doom_concat(prefix, "0");
    doom_concat(prefix, doom_itoa(VERSION % 100, 10));
    doom_concat(prefix, "-");

    int length = directory_length + doom_strlen(prefix) + doom_strlen(profile) +
                 (*profile != 0) + doom_strlen(suffix);
    if (length >= sizeof(score_path))
        return 0;

    doom_memcpy(score_path, config, directory_length);
    doom_strcpy(score_path + directory_length, prefix);
    if (*profile)
    {
        doom_concat(score_path, profile);
        doom_concat(score_path, ".");
    }
    doom_concat(score_path, suffix);
    return length - 1;
}

static void SB_MapLumpName(char* name, int map_index)
{
    int episode = map_index / 9 + 1;
    int map = gamemode == commercial ? map_index + 1 : map_index % 9 + 1;
    P_MapLumpName(name, episode, map);
}

static int SB_NextMap(int current, int step)
{
    int map_index = current;
    for (int i = 1; i < SCORE_LEVELS; ++i)
    {
        map_index = (map_index + step + SCORE_LEVELS) % SCORE_LEVELS;
        if (available_maps[map_index])
            return map_index;
    }
    return current;
}

static int SB_LoadBanks(char* path, int bank_offset)
{
    int latest_bank = -1;
    for (int bank = 0; bank < 2; ++bank)
    {
        path[bank_offset] = '0' + bank;
        void* file = doom_open(path, "rb");
        if (!file)
            continue;
        int size = doom_read(file, next_scoreboard, sizeof(next_scoreboard));
        doom_close(file);
        doom_boolean ascii = size == SCORE_ASCII_FILE_SIZE && next_scoreboard[3] == '2';
        doom_boolean utf16 = size == SCORE_FILE_SIZE && next_scoreboard[3] == '3';
        if ((!ascii && !utf16) ||
            next_scoreboard[0] != 'D' || next_scoreboard[1] != 'S' ||
            next_scoreboard[2] != 'C' ||
            SB_ReadNumber(next_scoreboard + 8) >= SCORE_LEVELS ||
            SB_ReadNumber(next_scoreboard + 12) != SB_Checksum(next_scoreboard, size))
            continue;

        unsigned int delta = SB_ReadNumber(next_scoreboard + 4) -
                             SB_ReadNumber(scoreboard + 4);
        if (latest_bank < 0 || (delta && delta < 0x80000000U))
        {
            if (ascii)
                SB_ImportAscii();
            else
                doom_memcpy(scoreboard, next_scoreboard, sizeof(scoreboard));
            latest_bank = bank;
        }
    }
    return latest_bank;
}

void SB_Init(const char* config, char* const* wad_paths)
{
    entering_score_name = false;
    score_write_failed = false;
    score_bank = -1;
    doom_memset(scoreboard, 0, sizeof(scoreboard));
    doom_memcpy(scoreboard, "DSC3", 4);
    for (int i = 0; i < SCORE_LEVELS; ++i)
    {
        char name[9];
        SB_MapLumpName(name, i);
        available_maps[i] = W_CheckNumForName(name) >= 0;
    }
    displayed_map = available_maps[0] ? 0 : SB_NextMap(0, 1);
    first_visible_row = 0;

    static const char hex[] = "0123456789abcdef";
    unsigned int wad_hash = SB_HashWads(wad_paths);
    char suffix[SCORE_HASH_DIGITS + sizeof(score_extension)];
    for (int i = 0; i < SCORE_HASH_DIGITS; ++i)
        suffix[i] = hex[(wad_hash >> (4 * (SCORE_HASH_DIGITS - 1 - i))) & 15];
    doom_strcpy(suffix + SCORE_HASH_DIGITS, score_extension);

    score_path_suffix = SB_VersionedPath(config, suffix);
    if (!score_path_suffix)
        return;

    score_bank = SB_LoadBanks(score_path, score_path_suffix);
    if (score_bank < 0)
    {
        // 버전이 붙은 기록이 없을 때 기존 경로에서 읽고, 새 경로의 첫 저장에는 0번 파일을 쓴다.
        char legacy_path[sizeof(score_path)];
        int length = doom_strlen(config);
        if (length + 1 + sizeof(suffix) <= sizeof(legacy_path))
        {
            doom_strcpy(legacy_path, config);
            legacy_path[length++] = '.';
            doom_strcpy(legacy_path + length, suffix);
            SB_LoadBanks(legacy_path, length + (int)sizeof(suffix) - 2);
        }
    }

    int last_map = SB_ReadNumber(scoreboard + 8);
    if (available_maps[last_map])
        displayed_map = last_map;
}

static unsigned long long SB_AchievementPoints(int completed, int total)
{
    if (completed <= 0 || total <= 0)
        return 0;

    return (unsigned long long)completed * SCORE_ACHIEVEMENT_POINTS / total;
}

static unsigned long long SB_TimeMilliseconds(unsigned int ticks)
{
    return (unsigned long long)ticks * SCORE_MILLISECONDS_PER_SECOND / TICRATE;
}

static unsigned int SB_CalculatePoints(int par_seconds)
{
    static const int skill_percent[] = {
        [sk_baby] = 70, [sk_easy] = 85, [sk_medium] = 100, [sk_hard] = 120, [sk_nightmare] = 150
    };
    const player_t* player = &players[consoleplayer];
    unsigned long long points = SB_AchievementPoints(player->killcount, totalkills)
                              + SB_AchievementPoints(player->itemcount, totalitems)
                              + SB_AchievementPoints(player->secretcount, totalsecret);
    if (par_seconds <= 0)
        par_seconds = SCORE_FALLBACK_PAR_SECONDS;
    unsigned long long time_limit = (unsigned long long)par_seconds * SCORE_MILLISECONDS_PER_SECOND;
    unsigned long long elapsed = SB_TimeMilliseconds(leveltime);
    if (elapsed < time_limit)
        points += time_limit - elapsed;

    points = points * skill_percent[gameskill] / 100;
    return points > DOOM_MAXINT ? DOOM_MAXINT : (unsigned int)points;
}

void SB_OfferRecord(int par_seconds)
{
    int map_index = gamemode == commercial ? gamemap - 1 : (gameepisode - 1) * 9 + gamemap - 1;
    if (!score_path_suffix || leveltime <= 0 || (unsigned int)gameskill > sk_nightmare ||
        (unsigned int)map_index >= SCORE_LEVELS)
        return;

    unsigned int points = SB_CalculatePoints(par_seconds);
    for (int rank = 0; rank < SCORE_ROWS; ++rank)
    {
        const unsigned char* record = SB_Record(scoreboard, map_index, rank);
        unsigned int saved_ticks = SB_ReadNumber(record);
        unsigned int saved_points = SB_ReadNumber(record + SCORE_POINTS_OFFSET);
        if (!saved_ticks || points > saved_points ||
            (points == saved_points && (unsigned int)leveltime < saved_ticks))
        {
            pending_map = map_index;
            pending_rank = rank;
            pending_ticks = leveltime;
            pending_points = points;
            pending_skill = gameskill;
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

doom_boolean SB_SetName(const doom_char_t* name)
{
    int length = D_TextUnits(name);
    if (length >= SCORE_NAME_CAPACITY)
        return false;
    D_CopyText(score_name, SCORE_NAME_CAPACITY, name);
    score_name_length = length;
    score_write_failed = false;
    return true;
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
        doom_memcpy(SB_Record(next_scoreboard, pending_map, row),
                    SB_Record(next_scoreboard, pending_map, row - 1), SCORE_RECORD_SIZE);

    unsigned char* record = SB_Record(next_scoreboard, pending_map, pending_rank);
    doom_memset(record, 0, SCORE_RECORD_SIZE);
    SB_WriteNumber(record, pending_ticks);
    SB_WriteNumber(record + SCORE_POINTS_OFFSET, pending_points);
    record[SCORE_SKILL_OFFSET] = pending_skill;
    D_WriteTextLE(record + SCORE_NAME_OFFSET, SCORE_NAME_CAPACITY, score_name);
    SB_WriteNumber(next_scoreboard + 4, SB_ReadNumber(scoreboard + 4) + 1);
    SB_WriteNumber(next_scoreboard + 8, pending_map);
    SB_WriteNumber(next_scoreboard + 12, SB_Checksum(next_scoreboard, SCORE_FILE_SIZE));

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
    displayed_map = pending_map;
    first_visible_row = 0;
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
                 key == ' ' || key == '-' || key == '_' || D_IsWideTextKey(key)))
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

static void SB_FormatMap(doom_char_t* text, int size, int map_index)
{
    char name[9];
    SB_MapLumpName(name, map_index);
    D_CopyAscii(text, size, name);
}

static void SB_FormatTime(doom_char_t* text, int size, unsigned int ticks)
{
    int seconds = ticks / TICRATE;
    int fractional = SB_TimeMilliseconds(ticks % TICRATE);
    D_CopyAscii(text, size, doom_itoa(seconds / 60, 10));
    D_AppendText(text, size, seconds % 60 < 10 ? DOOM_TEXT(":0") : DOOM_TEXT(":"));
    SB_AppendNumber(text, size, seconds % 60);
    D_AppendText(text, size, DOOM_TEXT("."));
    if (fractional < 100)
        D_AppendText(text, size, DOOM_TEXT("0"));
    if (fractional < 10)
        D_AppendText(text, size, DOOM_TEXT("0"));
    SB_AppendNumber(text, size, fractional);
}

static void SB_CycleMap(int step)
{
    int map_index = SB_NextMap(displayed_map, step);
    if (map_index != displayed_map)
    {
        displayed_map = map_index;
        first_visible_row = 0;
    }
}

static doom_boolean SB_CanScrollDown(void)
{
    int next_row = first_visible_row + SCORE_VISIBLE_ROWS;
    return next_row < SCORE_ROWS && SB_ReadNumber(SB_Record(scoreboard, displayed_map, next_row));
}

doom_boolean SB_BoardKey(int key)
{
    switch (key)
    {
        case KEY_LEFTARROW:
            SB_CycleMap(-1);
            return true;
        case KEY_RIGHTARROW:
            SB_CycleMap(1);
            return true;
        case KEY_UPARROW:
            if (first_visible_row > 0)
                --first_visible_row;
            return true;
        case KEY_DOWNARROW:
            if (SB_CanScrollDown())
                ++first_visible_row;
            return true;
        default:
            return false;
    }
}

void SB_DrawBoard(void)
{
    enum { RANK_X = 12, NAME_X = 32, SKILL_X = 128, TIME_X = 200, POINTS_RIGHT = SCREENWIDTH - 12 };
    doom_char_t line[64];

    V_DarkenScreen(SCOREBOARD_TOP);
    M_WriteText(NAME_X, 80, D_Text(TXT_SCOREBOARD_TITLE));
    M_WriteText(NAME_X, 187, D_Text(TXT_SCOREBOARD_OPEN_MENU));
    SB_FormatMap(line, DOOM_TEXT_CAPACITY(line), displayed_map);
    M_WriteText(TIME_X, 80, line);

    if (!SB_ReadNumber(SB_Record(scoreboard, displayed_map, 0)))
    {
        const doom_char_t* message = D_Text(TXT_SCOREBOARD_EMPTY);
        M_WriteText((SCREENWIDTH - M_StringWidth(message)) / 2, 128, message);
        return;
    }

    M_WriteText(NAME_X, 98, D_Text(TXT_SCOREBOARD_NAME));
    M_WriteText(SKILL_X, 98, D_Text(TXT_SCOREBOARD_SKILL));
    M_WriteText(TIME_X, 98, D_Text(TXT_SCOREBOARD_TIME));

    const doom_char_t* points_label = D_Text(TXT_SCOREBOARD_POINTS);
    M_WriteText(POINTS_RIGHT - M_StringWidth(points_label), 98, points_label);
    if (first_visible_row > 0 || SB_CanScrollDown())
        M_WriteText(NAME_X, 174, D_Text(TXT_SCOREBOARD_SCROLL));

    for (int i = 0; i < SCORE_VISIBLE_ROWS; ++i)
    {
        int row = first_visible_row + i;
        const unsigned char* record = SB_Record(scoreboard, displayed_map, row);
        unsigned int ticks = SB_ReadNumber(record);
        if (!ticks)
            break;
        int y = 111 + i * 12;
        D_CopyAscii(line, DOOM_TEXT_CAPACITY(line), doom_itoa(row + 1, 10));
        M_WriteText(RANK_X, y, line);
        D_ReadTextLE(line, SCORE_NAME_CAPACITY, record + SCORE_NAME_OFFSET);
        M_WriteText(NAME_X, y, line);
        M_WriteText(SKILL_X, y, D_SkillName((skill_t)record[SCORE_SKILL_OFFSET]));
        SB_FormatTime(line, DOOM_TEXT_CAPACITY(line), ticks);
        M_WriteText(TIME_X, y, line);
        D_CopyAscii(line, DOOM_TEXT_CAPACITY(line), doom_itoa(SB_ReadNumber(record + SCORE_POINTS_OFFSET), 10));
        M_WriteText(POINTS_RIGHT - M_StringWidth(line), y, line);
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

    SB_FormatMap(line, DOOM_TEXT_CAPACITY(line), pending_map);
    D_AppendText(line, DOOM_TEXT_CAPACITY(line), DOOM_TEXT(" / "));
    D_AppendText(line, DOOM_TEXT_CAPACITY(line), D_SkillName(pending_skill));
    D_AppendText(line, DOOM_TEXT_CAPACITY(line), DOOM_TEXT(" / "));
    D_AppendText(line, DOOM_TEXT_CAPACITY(line), D_Text(TXT_SCOREBOARD_POINTS));
    D_AppendText(line, DOOM_TEXT_CAPACITY(line), DOOM_TEXT(" "));
    SB_AppendNumber(line, DOOM_TEXT_CAPACITY(line), pending_points);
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
