#ifndef CATJUMP_RECORDS_H
#define CATJUMP_RECORDS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t generation;
    uint64_t high_score;
} records_t;

// 저장 파일 중 검증을 통과한 가장 최근 기록을 읽는다. 없으면 0점이다
void records_load(records_t* records);
// score가 최고기록보다 높으면 최고기록으로 두고 저장한다. 저장에 실패하면 false
bool records_update_high_score(records_t* records, uint64_t score);

#endif
