#include "records.h"

#include "platform.h"

enum {
    HEADER_SIZE = 8, WORD_SIZE = 4,
    LEGACY_HASH = HEADER_SIZE + RECORD_COUNT * WORD_SIZE,
    ROW_SIZE = WORD_SIZE + RECORD_NAME_MAX * 2,
    HASH_OFFSET = HEADER_SIZE + RECORD_COUNT * ROW_SIZE
};
static const char *const paths[] = {"/TETRIS0.DAT", "/TETRIS1.DAT"};
static const uint32_t LEGACY_MAGIC = UINT32_C(0x46424c31);
static const uint32_t MAGIC = UINT32_C(0x46424c32);

static uint32_t read_word(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 |
           (uint32_t)bytes[2] << 8 | bytes[3];
}

static void write_word(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)(value >> 24);
    bytes[1] = (uint8_t)(value >> 16);
    bytes[2] = (uint8_t)(value >> 8);
    bytes[3] = (uint8_t)value;
}

static uint32_t checksum(const uint8_t *bytes, unsigned count)
{
    uint32_t hash = UINT32_C(2166136261);
    for (unsigned i = 0; i < count; ++i) hash = (hash ^ bytes[i]) * UINT32_C(16777619);
    return hash;
}

void records_load(Records *records)
{
    *records = (Records){.generation = 0};
    bool found = false;
    for (unsigned i = 0; i < sizeof paths / sizeof paths[0]; ++i) {
        uint8_t bytes[HASH_OFFSET + WORD_SIZE];
        const bool named = platform_read_record(paths[i], bytes, sizeof bytes) &&
            read_word(bytes) == MAGIC && read_word(bytes + HASH_OFFSET) == checksum(bytes, HASH_OFFSET);
        if (!named && (!platform_read_record(paths[i], bytes, LEGACY_HASH + WORD_SIZE) ||
                       read_word(bytes) != LEGACY_MAGIC ||
                       read_word(bytes + LEGACY_HASH) != checksum(bytes, LEGACY_HASH))) {
            continue;
        }
        const uint32_t generation = read_word(bytes + WORD_SIZE);
        const uint32_t distance = generation - records->generation;
        if (found && (distance == 0 || distance > UINT32_MAX / 2u)) continue;

        records->generation = generation;
        for (int j = 0; j < RECORD_COUNT; ++j) {
            Record *record = &records->entries[j];
            const uint8_t *row = bytes + HEADER_SIZE + j * (named ? ROW_SIZE : WORD_SIZE);
            record->score = read_word(row);
            for (int c = 0; c < RECORD_NAME_MAX; ++c) {
                const uint8_t *glyph = row + WORD_SIZE + 2 * c;
                record->name[c] = named ? (uint16_t)((uint16_t)glyph[0] << 8 | glyph[1]) : 0;
            }
            record->name[RECORD_NAME_MAX] = 0;
        }
        found = true;
    }
}

int records_rank(const Records *records, uint32_t score)
{
    for (int i = 0; i < RECORD_COUNT; ++i) {
        if (score > records->entries[i].score) return i;
    }
    return -1;
}

int records_add(Records *records, uint32_t score, const uint16_t *name)
{
    const int rank = records_rank(records, score);
    if (rank < 0) return -1;

    for (int j = RECORD_COUNT - 1; j > rank; --j) records->entries[j] = records->entries[j - 1];
    Record *entry = &records->entries[rank];
    *entry = (Record){.score = score};
    for (int i = 0; i < RECORD_NAME_MAX && name[i]; ++i) entry->name[i] = name[i];
    records->dirty = true;
    return rank;
}

bool records_save(Records *records)
{
    if (!records->dirty) return true;

    const uint32_t generation = records->generation + 1;
    uint8_t bytes[HASH_OFFSET + WORD_SIZE];
    write_word(bytes, MAGIC);
    write_word(bytes + WORD_SIZE, generation);
    for (int i = 0; i < RECORD_COUNT; ++i) {
        const Record *entry = &records->entries[i];
        uint8_t *row = bytes + HEADER_SIZE + i * ROW_SIZE;
        write_word(row, entry->score);
        for (int c = 0; c < RECORD_NAME_MAX; ++c) {
            row[WORD_SIZE + 2 * c] = (uint8_t)(entry->name[c] >> 8);
            row[WORD_SIZE + 2 * c + 1] = (uint8_t)entry->name[c];
        }
    }
    write_word(bytes + HASH_OFFSET, checksum(bytes, HASH_OFFSET));

    // 다음 세대의 기록은 다른 파일에 써서 마지막 정상 기록을 보존한다.
    if (!platform_write_record(paths[generation % (sizeof paths / sizeof paths[0])],
                               bytes, sizeof bytes)) {
        return false;
    }
    records->generation = generation;
    records->dirty = false;
    return true;
}
