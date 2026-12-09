#include "sound_settings.h"

#include "bgm.h"
#include "platform.h"

// 저장 형식: 매직, 세대, 볼륨, FNV-1a 체크섬. 모두 빅엔디언 32비트 값이다
enum { WORD_SIZE = 4, VOLUME_OFFSET = 2 * WORD_SIZE, HASH_OFFSET = VOLUME_OFFSET + WORD_SIZE };
static const char *const paths[] = {"TETRISS0.DAT", "TETRISS1.DAT"};
static const uint32_t MAGIC = UINT32_C(0x54535631);  // "TSV1"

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

void sound_settings_load(SoundSettings *settings)
{
    *settings = (SoundSettings){.generation = 0, .saved_volume = bgm_volume()};
    bool found = false;
    for (unsigned i = 0; i < sizeof paths / sizeof paths[0]; ++i) {
        uint8_t bytes[HASH_OFFSET + WORD_SIZE];
        if (!platform_read_record(paths[i], bytes, sizeof bytes) || read_word(bytes) != MAGIC ||
            read_word(bytes + HASH_OFFSET) != checksum(bytes, HASH_OFFSET) ||
            read_word(bytes + VOLUME_OFFSET) > BGM_MAX_VOLUME) {
            continue;
        }
        const uint32_t generation = read_word(bytes + WORD_SIZE);
        const uint32_t distance = generation - settings->generation;
        if (found && (distance == 0 || distance > UINT32_MAX / 2u)) continue;

        settings->generation = generation;
        settings->saved_volume = (int)read_word(bytes + VOLUME_OFFSET);
        found = true;
    }
    bgm_set_volume(settings->saved_volume);
}

bool sound_settings_save(SoundSettings *settings)
{
    const int volume = bgm_volume();
    if (volume == settings->saved_volume) return true;

    const uint32_t generation = settings->generation + 1;
    uint8_t bytes[HASH_OFFSET + WORD_SIZE];
    write_word(bytes, MAGIC);
    write_word(bytes + WORD_SIZE, generation);
    write_word(bytes + VOLUME_OFFSET, (uint32_t)volume);
    write_word(bytes + HASH_OFFSET, checksum(bytes, HASH_OFFSET));

    // 다음 세대는 다른 파일에 써서 마지막 정상 설정을 보존한다.
    if (!platform_write_record(paths[generation % (sizeof paths / sizeof paths[0])], bytes, sizeof bytes)) {
        return false;
    }
    settings->generation = generation;
    settings->saved_volume = volume;
    return true;
}
