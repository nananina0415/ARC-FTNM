// MIDI → OPL3 소프트웨어 신디사이저. 설명은 midi.h.
//
// OPL3 음성 18개(bank 0의 채널 0~8, bank 1의 채널 0~8)에 MIDI 음을 하나씩 배정한다.
// 악기는 DMX GENMIDI 형식이다(값은 리틀 엔디언이라 바이트 단위로 읽는다).
//   lump: "#OPL_II#" 8바이트, 악기 175개 × 36바이트, 이름 175개 × 32바이트
//   악기: flags(u16) fine_tuning(u8) fixed_note(u8) voice[2]
//     flags bit0: 고정 음높이(fixed_note로 연주), bit2: 두 음성(voice[1]도 함께 연주)
//   voice(16바이트): 모듈레이터 6바이트, feedback(레지스터 0xC0 값), 캐리어 6바이트, 미사용 1,
//     base_note_offset(s16, 반음)
//   오퍼레이터 6바이트: 0x20 값, 0x60 값, 0x80 값, 0xE0 값, KSL(0x40의 상위 2비트), 출력 레벨(0x40 하위 6비트)
//   악기 0~127은 GM 프로그램, 128~174는 퍼커션(MIDI 채널 10의 노트 35~81)이다.
//   채널 10의 GS 확장 노트(27~34, 82~87)는 비슷한 GM 퍼커션으로 바꿔 연주한다(percussion_key).

#include "midi.h"
#include "device/opl.h"
#include <stdint.h>

#define GENMIDI_MAGIC_SIZE 8
#define GENMIDI_INSTRUMENTS 175
#define GENMIDI_INSTRUMENT_SIZE 36
#define PERCUSSION_CHANNEL 9
#define PERCUSSION_FIRST 35
#define PERCUSSION_LAST 81

#define VOICES 18
#define CHANNELS 16

#define FLAG_FIXED 0x0001
#define FLAG_DOUBLE 0x0004

typedef struct {
    uint8_t tremolo, attack, sustain, waveform, ksl, level;
} operator_t;

typedef struct {
    operator_t modulator, carrier;
    uint8_t feedback;
    int note_offset;
} patch_voice_t;

typedef struct {
    unsigned flags;
    int fine_tuning;
    int fixed_note;
    patch_voice_t voice[2];
} patch_t;

typedef struct {
    int program, volume, expression, pan, bend;
} channel_t;

typedef struct {
    int active;
    unsigned age;
    unsigned released;     // 꺼진 순서(release_counter). 빈 음성 중 가장 오래전에 꺼진 것을 고른다
    int channel, key;      // MIDI 채널과 받은 노트 번호(note off 비교용)
    int velocity;
    int note;              // 실제로 연주하는 노트(고정 음높이·오프셋 적용)
    int detune;            // 1/32 반음 단위
    const patch_voice_t* patch;
    unsigned block_fnum;   // 마지막에 쓴 0xB0 값(key-on 비트 제외)
} voice_t;

static patch_t patches[GENMIDI_INSTRUMENTS];
static int patches_ready;
static channel_t channels[CHANNELS];
static voice_t voices[VOICES];
static unsigned age_counter;
static unsigned release_counter;

// 채널 c(0~8)의 모듈레이터 오퍼레이터 번호. 캐리어는 +3이다.
static const uint8_t modulator_slot[9] = { 0, 1, 2, 8, 9, 10, 16, 17, 18 };

// C(반음 0)부터 다음 옥타브 C까지의 F-number(block 4에서 C4 = 261.7 Hz, A4 = 440.0 Hz).
// F-number = 주파수 × 2^(20 - block) / 49716.
static const uint16_t fnum_table[13] = { 345, 366, 387, 410, 435, 461, 488, 517, 548, 580, 615, 651, 690 };

// MIDI 값(0~127)을 OPL 감쇠 단위(0.75 dB)로: round(40·log10(127 / x) / 0.75), 63에서 자른다.
static const uint8_t attenuation[128] = {
    63, 63, 63, 63, 63, 63, 63, 63, 63, 61, 59, 57, 55, 53, 51, 49,
    48, 47, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 33,
    32, 31, 31, 30, 29, 29, 28, 27, 27, 26, 26, 25, 25, 24, 24, 23,
    23, 22, 22, 21, 21, 20, 20, 19, 19, 19, 18, 18, 17, 17, 17, 16,
    16, 16, 15, 15, 14, 14, 14, 13, 13, 13, 13, 12, 12, 12, 11, 11,
    11, 10, 10, 10, 10,  9,  9,  9,  8,  8,  8,  8,  7,  7,  7,  7,
     6,  6,  6,  6,  6,  5,  5,  5,  5,  4,  4,  4,  4,  4,  3,  3,
     3,  3,  3,  2,  2,  2,  2,  2,  1,  1,  1,  1,  1,  0,  0,  0,
};

static unsigned voice_bank(int v) { return v >= 9 ? 0x100 : 0; }
static unsigned voice_channel(int v) { return (unsigned)(v % 9); }

// 레벨(0x40)은 볼륨과 함께 write_levels가 쓴다
static void write_operator(int v, unsigned slot, const operator_t* op) {
    unsigned bank = voice_bank(v);
    opl_write(bank | (0x20 + slot), op->tremolo);
    opl_write(bank | (0x60 + slot), op->attack);
    opl_write(bank | (0x80 + slot), op->sustain);
    opl_write(bank | (0xE0 + slot), op->waveform);
}

static int clamp_level(int level) { return level > 63 ? 63 : level; }

// 캐리어 감쇠 = 악기 레벨 + velocity·채널 볼륨·expression 감쇠. 덧셈 연결(0xC0 bit0)이면 모듈레이터도 소리라 같이 줄인다.
static int extra_attenuation(const voice_t* voice) {
    const channel_t* ch = &channels[voice->channel];
    return attenuation[voice->velocity] + attenuation[ch->volume] + attenuation[ch->expression];
}

static void write_levels(int v) {
    const voice_t* voice = &voices[v];
    const patch_voice_t* p = voice->patch;
    unsigned bank = voice_bank(v);
    unsigned slot = modulator_slot[voice_channel(v)];
    int extra = extra_attenuation(voice);
    int modulator = p->modulator.level & 0x3F;
    if (p->feedback & 1) modulator = clamp_level(modulator + extra);
    int carrier = clamp_level((p->carrier.level & 0x3F) + extra);
    opl_write(bank | (0x40 + slot), (p->modulator.ksl & 0xC0) | (unsigned)modulator);
    opl_write(bank | (0x40 + slot + 3), (p->carrier.ksl & 0xC0) | (unsigned)carrier);
}

// 0xC0: 피드백·연결(악기) + 출력 채널(OPL3 bit4 왼쪽, bit5 오른쪽).
// 원본 둠(DMX, OPL2 모노)처럼 MIDI 팬과 상관없이 양쪽으로 낸다. 곡이 악기를 좌우 끝으로 나눠도
// 한쪽 스피커만 있는 장치에서 악기가 통째로 빠지지 않는다. 팬 값은 channels[].pan에 기록만 한다.
static void write_pan(int v) {
    const voice_t* voice = &voices[v];
    opl_write(voice_bank(v) | (0xC0 + voice_channel(v)), (voice->patch->feedback & 0x0F) | 0x30);
}

// 음높이 = 노트 + pitch bend(±2반음) + detune, 1/32 반음 단위로 계산해 F-number를 보간한다.
// DMX(원본 둠의 음악 엔진)처럼 MIDI 노트를 표준 음높이보다 한 옥타브 높게 낸다(노트 60 = 523 Hz).
// GENMIDI 악기의 base_note_offset은 이 음높이를 기준으로 정해져 있다.
static unsigned block_fnum(const voice_t* voice) {
    int bend = (channels[voice->channel].bend - 8192) * 64 / 8192;
    int pos = voice->note * 32 + bend + voice->detune;
    if (pos < 0) pos = 0;
    int semis = pos / 32, frac = pos % 32;
    int octave = semis / 12, step = semis % 12;
    int fnum = fnum_table[step] + (fnum_table[step + 1] - fnum_table[step]) * frac / 32;
    int block = octave;
    if (block < 0) {
        fnum >>= -block;
        block = 0;
    } else if (block > 7) {
        fnum <<= block - 7;
        block = 7;
    }
    if (fnum > 1023) fnum = 1023;
    return ((unsigned)block << 10) | (unsigned)fnum;
}

static void write_frequency(int v, int key_on) {
    voice_t* voice = &voices[v];
    unsigned bank = voice_bank(v), c = voice_channel(v);
    voice->block_fnum = block_fnum(voice);
    opl_write(bank | (0xA0 + c), voice->block_fnum & 0xFF);
    opl_write(bank | (0xB0 + c), (key_on ? 0x20 : 0) | (voice->block_fnum >> 8));
}

static void key_off(int v) {
    voice_t* voice = &voices[v];
    unsigned bank = voice_bank(v), c = voice_channel(v);
    opl_write(bank | (0xB0 + c), voice->block_fnum >> 8);
    voice->active = 0;
    voice->released = release_counter++;
}

// 빈 음성 중 가장 오래전에 꺼진 것, 빈 음성이 없으면 가장 오래 울린 음성을 끄고 쓴다.
// 방금 끈 음성을 같은 순간에 다시 켜면 OPL3가 key-off를 보지 못해 엔벨로프가 다시 시작하지 않으므로
// (note off와 다음 note on이 같은 시각인 곡), 다른 빈 음성이 있으면 그것을 먼저 쓴다.
static int allocate_voice(void) {
    int oldest = 0, free_voice = -1;
    for (int v = 0; v < VOICES; v++) {
        if (!voices[v].active) {
            if (free_voice < 0 || voices[v].released - voices[free_voice].released > (~0u >> 1))
                free_voice = v;
        } else if (voices[v].age < voices[oldest].age) {
            oldest = v;
        }
    }
    if (free_voice >= 0) return free_voice;
    key_off(oldest);
    return oldest;
}

static void note_off(int channel, int key) {
    for (int v = 0; v < VOICES; v++)
        if (voices[v].active && voices[v].channel == channel && voices[v].key == key) key_off(v);
}

// GENMIDI에 없는 드럼 건반(GS 확장 27~34, 82~87)을 소리 종류가 비슷한 GM 드럼(35~81)으로 바꾼다. 0이면 소리 내지 않는다
static int percussion_key(int key) {
    static const uint8_t low[8] = {
        76,  // 27 High Q → Hi Wood Block
        39,  // 28 Slap → Hand Clap
        69,  // 29 Scratch Push → Cabasa
        69,  // 30 Scratch Pull → Cabasa
        75,  // 31 Sticks → Claves
        75,  // 32 Square Click → Claves
        76,  // 33 Metronome Click → Hi Wood Block
        81,  // 34 Metronome Bell → Open Triangle
    };
    static const uint8_t high[6] = {
        69,  // 82 Shaker → Cabasa
        54,  // 83 Jingle Bell → Tambourine
        81,  // 84 Belltree → Open Triangle
        75,  // 85 Castanets → Claves
        41,  // 86 Mute Surdo → Low Floor Tom
        43,  // 87 Open Surdo → High Floor Tom
    };
    if (key >= PERCUSSION_FIRST && key <= PERCUSSION_LAST) return key;
    if (key >= 27 && key < PERCUSSION_FIRST) return low[key - 27];
    if (key > PERCUSSION_LAST && key <= 87) return high[key - PERCUSSION_LAST - 1];
    return 0;
}

static void note_on(int channel, int key, int velocity) {
    int index;
    if (channel == PERCUSSION_CHANNEL) {
        int drum = percussion_key(key);
        if (!drum) return;
        index = 128 + drum - PERCUSSION_FIRST;
    } else {
        index = channels[channel].program;
    }
    const patch_t* patch = &patches[index];
    int played = (patch->flags & FLAG_FIXED) ? patch->fixed_note : key;
    int count = (patch->flags & FLAG_DOUBLE) ? 2 : 1;
    for (int i = 0; i < count; i++) {
        int v = allocate_voice();
        voice_t* voice = &voices[v];
        voice->active = 1;
        voice->age = age_counter++;
        voice->channel = channel;
        voice->key = key;
        voice->velocity = velocity;
        voice->patch = &patch->voice[i];
        // DMX처럼 고정 음높이 악기에는 base_note_offset을 더하지 않고, 0~95 밖의 노트는 옥타브 단위로 접는다
        int note = (patch->flags & FLAG_FIXED) ? played : played + patch->voice[i].note_offset;
        while (note < 0) note += 12;
        while (note > 95) note -= 12;
        voice->note = note;
        // 두 번째 음성은 fine_tuning(128 = 그대로)만큼 어긋나게 해 두 음성이 겹쳐 두껍게 들린다
        voice->detune = i ? (patch->fine_tuning - 128) / 2 : 0;
        unsigned slot = modulator_slot[voice_channel(v)];
        write_operator(v, slot, &voice->patch->modulator);
        write_operator(v, slot + 3, &voice->patch->carrier);
        write_levels(v);
        write_pan(v);
        write_frequency(v, 1);
    }
}

static void for_channel_voices(int channel, void (*update)(int)) {
    for (int v = 0; v < VOICES; v++)
        if (voices[v].active && voices[v].channel == channel) update(v);
}

static void update_frequency(int v) { write_frequency(v, 1); }

static void all_notes_off(int channel) {
    for (int v = 0; v < VOICES; v++)
        if (voices[v].active && voices[v].channel == channel) key_off(v);
}

static void control_change(int channel, int controller, int value) {
    channel_t* ch = &channels[channel];
    switch (controller) {
    case 7:   ch->volume = value; for_channel_voices(channel, write_levels); break;
    case 10:  ch->pan = value; for_channel_voices(channel, write_pan); break;
    case 11:  ch->expression = value; for_channel_voices(channel, write_levels); break;
    case 121: // reset all controllers
        ch->expression = 127;
        ch->bend = 8192;
        for_channel_voices(channel, write_levels);
        for_channel_voices(channel, update_frequency);
        break;
    case 120: // all sound off
    case 123: // all notes off
        all_notes_off(channel);
        break;
    default:  // bank select, sustain, mono/poly 등은 쓰지 않는다
        break;
    }
}

static void reset_synth(void) {
    opl_write(0x105, 0x01);  // OPL3 모드(bank 1, 18채널, 출력 채널 선택)
    opl_write(0x104, 0x00);  // 4-오퍼레이터 연결 끔
    opl_write(0x001, 0x20);  // 파형 선택 허용
    opl_write(0x008, 0x00);
    opl_write(0x0BD, 0x00);  // 리듬 모드 끔, 트레몰로·비브라토 깊이 기본
    for (int v = 0; v < VOICES; v++) {
        voices[v].active = 0;
        voices[v].released = 0;
        voices[v].block_fnum = 0;
        opl_write(voice_bank(v) | (0xB0 + voice_channel(v)), 0x00);
    }
    for (int c = 0; c < CHANNELS; c++) {
        channels[c].program = 0;
        channels[c].volume = 100;
        channels[c].expression = 127;
        channels[c].pan = 64;
        channels[c].bend = 8192;
    }
    age_counter = 0;
    // 꺼진 순서는 1부터 센다. 한 번도 쓰지 않은 음성(0)이 먼저 골라진다
    release_counter = 1;
}

static void read_operator(operator_t* op, const uint8_t* b) {
    op->tremolo = b[0];
    op->attack = b[1];
    op->sustain = b[2];
    op->waveform = b[3];
    op->ksl = b[4];
    op->level = b[5];
}

int midi_set_patches(const void* genmidi, long len) {
    static const char magic[GENMIDI_MAGIC_SIZE] = { '#', 'O', 'P', 'L', '_', 'I', 'I', '#' };
    const uint8_t* b = (const uint8_t*)genmidi;
    if (!b || len < GENMIDI_MAGIC_SIZE + GENMIDI_INSTRUMENTS * GENMIDI_INSTRUMENT_SIZE) return -1;
    for (int i = 0; i < GENMIDI_MAGIC_SIZE; i++)
        if (b[i] != (uint8_t)magic[i]) return -1;
    for (int i = 0; i < GENMIDI_INSTRUMENTS; i++) {
        const uint8_t* in = b + GENMIDI_MAGIC_SIZE + i * GENMIDI_INSTRUMENT_SIZE;
        patch_t* p = &patches[i];
        p->flags = (unsigned)in[0] | ((unsigned)in[1] << 8);
        p->fine_tuning = in[2];
        p->fixed_note = in[3];
        for (int k = 0; k < 2; k++) {
            const uint8_t* vb = in + 4 + k * 16;
            patch_voice_t* pv = &p->voice[k];
            read_operator(&pv->modulator, vb);
            pv->feedback = vb[6];
            read_operator(&pv->carrier, vb + 7);
            pv->note_offset = (int16_t)((unsigned)vb[14] | ((unsigned)vb[15] << 8));
        }
    }
    reset_synth();
    patches_ready = 1;
    return 0;
}

int midi_write(unsigned long msg) {
    if (!patches_ready) return -1;
    int status = (int)(msg & 0xF0);
    int channel = (int)(msg & 0x0F);
    int data1 = (int)((msg >> 8) & 0x7F);
    int data2 = (int)((msg >> 16) & 0x7F);
    switch (status) {
    case 0x80: note_off(channel, data1); break;
    case 0x90:
        if (data2 == 0) note_off(channel, data1);
        else note_on(channel, data1, data2);
        break;
    case 0xB0: control_change(channel, data1, data2); break;
    case 0xC0: channels[channel].program = data1; break;
    case 0xE0:
        channels[channel].bend = data1 | (data2 << 7);
        for_channel_voices(channel, update_frequency);
        break;
    default: break;
    }
    return 0;
}
