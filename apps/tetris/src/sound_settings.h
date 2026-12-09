#pragma once

#include "utils.h"

// 음악 볼륨 저장. 설정 중 SD(Windows는 실행 디렉터리)에 남기는 것은 볼륨뿐이다
typedef struct {
    uint32_t generation;
    int saved_volume;
} SoundSettings;

// 저장 파일 중 검증을 통과한 가장 최근 볼륨을 음악에 적용한다. 없으면 기본 볼륨이다
void sound_settings_load(SoundSettings *settings);
// 지금 볼륨이 저장한 값과 다르면 저장한다. 저장에 실패하면 false
bool sound_settings_save(SoundSettings *settings);
