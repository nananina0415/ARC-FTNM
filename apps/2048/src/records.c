#include "records.h"

#include "platform.h"

static const uint64_t RECORD_MAGIC = UINT64_C(0x3230343852454331);
static const char* const paths[] = {"/2048-v1.r0", "/2048-v1.r1"};

// 기록은 SD와 PC에서 같은 파일을 읽을 수 있도록 빅엔디언 64비트 값으로 저장한다.
enum {
    WORD_SIZE = 8, MAGIC_WORD = 0, GENERATION_WORD, BEST_WORD, TIMES_WORD,
    TILES_WORD = TIMES_WORD + RECORD_LIMIT,
    CHECKSUM_WORD = TILES_WORD + RECORD_LIMIT,
    RECORD_BYTES = WORD_SIZE * (CHECKSUM_WORD + 1)
};

static uint64_t read_word(const uint8_t* data, unsigned word)
{
    const uint8_t* bytes = data + word * WORD_SIZE;
    uint64_t value = 0;
    for (unsigned i = 0; i < WORD_SIZE; ++i) value = (value << 8) | bytes[i];
    return value;
}

static void write_word(uint8_t* data, unsigned word, uint64_t value)
{
    uint8_t* bytes = data + word * WORD_SIZE;
    for (unsigned i = WORD_SIZE; i > 0; --i) {
        bytes[i - 1] = (uint8_t)value;
        value >>= 8;
    }
}

static uint64_t checksum(const uint8_t* bytes)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned i = 0; i < CHECKSUM_WORD * WORD_SIZE; ++i) {
        hash = (hash ^ bytes[i]) * UINT64_C(1099511628211);
    }
    return hash;
}

static bool load_rankings(const char* path, rankings_t* rankings)
{
    uint8_t bytes[RECORD_BYTES];
    if (!platform_read_record(path, bytes, sizeof(bytes)) ||
        read_word(bytes, MAGIC_WORD) != RECORD_MAGIC ||
        read_word(bytes, CHECKSUM_WORD) != checksum(bytes)) return false;

    rankings->generation = read_word(bytes, GENERATION_WORD);
    rankings->best_score = read_word(bytes, BEST_WORD);
    for (unsigned i = 0; i < RECORD_LIMIT; ++i) {
        rankings->times_ms[i] = read_word(bytes, TIMES_WORD + i);
        rankings->tiles[i] = read_word(bytes, TILES_WORD + i);
    }
    return true;
}

void records_load(records_t* records)
{
    *records = (records_t){0};
    for (unsigned i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        rankings_t rankings;
        if (load_rankings(paths[i], &rankings) && rankings.generation > records->rankings.generation) {
            records->rankings = rankings;
        }
    }
}

void records_update_best(records_t* records, uint64_t score)
{
    if (score > records->rankings.best_score) {
        records->rankings.best_score = score;
        records->dirty = true;
    }
}

static bool insert_record(uint64_t entries[RECORD_LIMIT], uint64_t value, bool descending)
{
    for (int i = 0; i < RECORD_LIMIT; ++i) {
        if (entries[i] != 0 && !(descending ? value > entries[i] : value < entries[i])) continue;
        for (int j = RECORD_LIMIT - 1; j > i; --j) entries[j] = entries[j - 1];
        entries[i] = value;
        return true;
    }
    return false;
}

void records_add_time(records_t* records, uint64_t elapsed_ms)
{
    // 0은 빈 순위를 뜻한다. 화면과 저장 파일의 최소 기록 단위는 1ms다.
    records->dirty |= insert_record(records->rankings.times_ms, elapsed_ms ? elapsed_ms : 1, false);
}

void records_add_tile(records_t* records, uint64_t tile)
{
    records->dirty |= insert_record(records->rankings.tiles, tile, true);
}

bool records_save(records_t* records)
{
    if (!records->dirty) return true;

    const uint64_t generation = records->rankings.generation + 1;
    uint8_t bytes[RECORD_BYTES];
    write_word(bytes, MAGIC_WORD, RECORD_MAGIC);
    write_word(bytes, GENERATION_WORD, generation);
    write_word(bytes, BEST_WORD, records->rankings.best_score);
    for (unsigned i = 0; i < RECORD_LIMIT; ++i) {
        write_word(bytes, TIMES_WORD + i, records->rankings.times_ms[i]);
        write_word(bytes, TILES_WORD + i, records->rankings.tiles[i]);
    }
    write_word(bytes, CHECKSUM_WORD, checksum(bytes));

    // 마지막 정상 파일을 남겨 두고 다른 파일에 새 기록을 쓴다.
    const char* path = paths[generation % (sizeof(paths) / sizeof(paths[0]))];
    if (!platform_write_record(path, bytes, sizeof(bytes))) return false;

    records->rankings.generation = generation;
    records->dirty = false;
    return true;
}
