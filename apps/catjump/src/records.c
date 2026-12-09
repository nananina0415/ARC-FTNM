#include "records.h"

#include "platform.h"

static const uint64_t RECORD_MAGIC = UINT64_C(0x4341544A4D505231);  // "CATJMPR1"
static const char* const paths[] = {"catjump-v1.r0", "catjump-v1.r1"};

// 기록은 SD와 PC에서 같은 파일을 읽을 수 있도록 빅엔디언 64비트 값으로 저장한다.
enum {
    WORD_SIZE = 8, MAGIC_WORD = 0, GENERATION_WORD, HIGH_SCORE_WORD, CHECKSUM_WORD,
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

void records_load(records_t* records)
{
    *records = (records_t){0};
    for (unsigned i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i) {
        uint8_t bytes[RECORD_BYTES];
        if (!platform_read_record(paths[i], bytes, sizeof(bytes)) ||
            read_word(bytes, MAGIC_WORD) != RECORD_MAGIC ||
            read_word(bytes, CHECKSUM_WORD) != checksum(bytes)) continue;
        const uint64_t generation = read_word(bytes, GENERATION_WORD);
        if (generation > records->generation) {
            records->generation = generation;
            records->high_score = read_word(bytes, HIGH_SCORE_WORD);
        }
    }
}

bool records_update_high_score(records_t* records, uint64_t score)
{
    if (score <= records->high_score) return true;
    records->high_score = score;

    const uint64_t generation = records->generation + 1;
    uint8_t bytes[RECORD_BYTES];
    write_word(bytes, MAGIC_WORD, RECORD_MAGIC);
    write_word(bytes, GENERATION_WORD, generation);
    write_word(bytes, HIGH_SCORE_WORD, records->high_score);
    write_word(bytes, CHECKSUM_WORD, checksum(bytes));

    // 마지막 정상 파일을 남겨 두고 다른 파일에 새 기록을 쓴다.
    const char* path = paths[generation % (sizeof(paths) / sizeof(paths[0]))];
    if (!platform_write_record(path, bytes, sizeof(bytes))) return false;
    records->generation = generation;
    return true;
}
