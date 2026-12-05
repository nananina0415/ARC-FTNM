#include "bgm.h"
#include "platform.h"

struct bgm_event {
    uint32_t time_us;
    uint32_t message;
};

#include "bgm_events.h"

enum {
    MIDI_CHANNELS = 16,
    MIDI_CHANNEL_MASK = MIDI_CHANNELS - 1,
    MIDI_COMMAND_MASK = 0xF0,
    MIDI_DATA_MASK = 0x7F,
    MIDI_NOTE_ON = 0x90,
    MIDI_CONTROL_CHANGE = 0xB0,
    MIDI_PROGRAM_CHANGE = 0xC0,
    MIDI_VOLUME = 7,
    MIDI_PAN = 10,
    MIDI_ALL_SOUND_OFF = 120,
    MIDI_RESET_CONTROLLERS = 121,
    MIDI_DEFAULT_VOLUME = 100,
    MIDI_CENTER_PAN = 64,
};

static const uint32_t loop_end_us = TETRIS_BGM_LOOP_AFTER_LAST_NOTE ? BGM_NOTE_END_US : BGM_TRACK_END_US;
static bool playing;
static uint64_t started_us;
static size_t next_event;
static int volume = BGM_MAX_VOLUME;
static uint8_t channel_volumes[MIDI_CHANNELS];

static void send_control(unsigned channel, unsigned control, unsigned value)
{
    platform_midi_send((MIDI_CONTROL_CHANGE | channel) | (control << 8) | (value << 16));
}

static void send_channel_volume(unsigned channel)
{
    send_control(channel, MIDI_VOLUME, channel_volumes[channel] * volume / BGM_MAX_VOLUME);
}

int bgm_volume(void)
{
    return volume;
}

bool bgm_set_volume(int requested_volume)
{
    if (requested_volume < 0) requested_volume = 0;
    if (requested_volume > BGM_MAX_VOLUME) requested_volume = BGM_MAX_VOLUME;
    if (requested_volume == volume) return false;
    volume = requested_volume;
    if (playing) {
        for (unsigned channel = 0; channel < MIDI_CHANNELS; ++channel) {
            send_channel_volume(channel);
            if (volume == 0) send_control(channel, MIDI_ALL_SOUND_OFF, 0);
        }
    }
    return true;
}

static void send_event(uint32_t message)
{
    const unsigned command = message & MIDI_COMMAND_MASK;
    const unsigned data1 = (message >> 8) & MIDI_DATA_MASK;
    const unsigned data2 = (message >> 16) & MIDI_DATA_MASK;
    if (command == MIDI_CONTROL_CHANGE && data1 == MIDI_VOLUME) {
        // 사용자 음량을 적용할 때도 곡에 지정된 채널별 음량 비율을 유지한다.
        const unsigned channel = message & MIDI_CHANNEL_MASK;
        channel_volumes[channel] = data2;
        send_channel_volume(channel);
    } else if (volume != 0 || command != MIDI_NOTE_ON || data2 == 0) {
        platform_midi_send(message);
    }
}

static void send_until(uint32_t time_us)
{
    while (next_event < sizeof bgm_events / sizeof *bgm_events && bgm_events[next_event].time_us <= time_us)
        send_event(bgm_events[next_event++].message);
}

void bgm_start(uint64_t now_us)
{
    playing = platform_midi_open();
    bgm_restart(now_us);
}

void bgm_restart(uint64_t now_us)
{
    if (!playing) return;
    // 곡의 채널별 초기값에 현재 사용자 음량을 적용한다.
    for (unsigned channel = 0; channel < MIDI_CHANNELS; ++channel) {
        send_control(channel, MIDI_ALL_SOUND_OFF, 0);
        send_control(channel, MIDI_RESET_CONTROLLERS, 0);
        channel_volumes[channel] = MIDI_DEFAULT_VOLUME;
        send_channel_volume(channel);
        send_control(channel, MIDI_PAN, MIDI_CENTER_PAN);
        platform_midi_send(MIDI_PROGRAM_CHANGE | channel);
    }
    started_us = now_us;
    next_event = 0;
}

void bgm_update(uint64_t now_us)
{
    if (!playing || now_us < started_us) return;
    uint64_t elapsed = now_us - started_us;
    if (elapsed >= loop_end_us) {
        send_until(loop_end_us);
        elapsed %= loop_end_us;
        bgm_restart(now_us - elapsed);
    }
    send_until((uint32_t)elapsed);
}

void bgm_stop(void)
{
    if (!playing) return;
    for (unsigned channel = 0; channel < MIDI_CHANNELS; ++channel)
        send_control(channel, MIDI_ALL_SOUND_OFF, 0);
    platform_midi_close();
    playing = false;
}
