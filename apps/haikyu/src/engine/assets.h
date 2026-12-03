#ifndef HAIKYU_ASSETS_H
#define HAIKYU_ASSETS_H

#include "presentation.h"

/* true이면 완료 콜백을 예약한다. 콜백 결과가 NULL이면 읽기 또는 디코딩 실패다. */
bool haikyu_load_bitmap(const char *url, haikyu_image_bitmap_callback callback, void *user_data);
bool haikyu_load_sound(haikyu_audio_context *context, const char *url,
                       haikyu_audio_buffer_callback callback, void *user_data);
bool haikyu_sprite_frame_at(const haikyu_image_bitmap *image, unsigned width, unsigned height,
                            size_t index, struct haikyu_sprite_frame *frame);

struct haikyu_effector {
    haikyu_audio_context *context;
    haikyu_audio_node *sound_gain;
    haikyu_audio *music;
    const char *music_url;
    haikyu_number music_volume, sound_volume;
    bool resumed;
};

bool haikyu_effector_init(struct haikyu_effector *effector);
void haikyu_effector_resume(struct haikyu_effector *effector);
void haikyu_effector_destroy(struct haikyu_effector *effector);
void haikyu_effector_set_sound_volume(struct haikyu_effector *effector, haikyu_number volume);
void haikyu_effector_set_music_volume(struct haikyu_effector *effector, haikyu_number volume);
void haikyu_effector_play_sound(const struct haikyu_effector *effector, haikyu_audio_buffer *buffer, haikyu_number gain);
/* URL은 곡을 교체하거나 정지할 때까지 유효해야 한다. */
void haikyu_effector_play_music(struct haikyu_effector *effector, const char *url);
void haikyu_effector_stop_music(struct haikyu_effector *effector);

#endif
