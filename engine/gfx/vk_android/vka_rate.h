// Window votes are preferences. The panel refresh is measured separately.
#pragma once
#include <stdint.h>
typedef struct { int requested, accepted, failures; uint64_t next; } vka_rate;
static inline int rate_due(vka_rate *s, int fps, uint64_t now) {
    if (fps != s->requested) {
        s->requested = fps;
        s->failures = 0;
        s->next = 0;
    }
    return fps != s->accepted && s->failures < 4 && now >= s->next;
}
static inline void rate_result(vka_rate *s, int result, uint64_t now) {
    if (!result) {
        s->accepted = s->requested;
        s->failures = 0;
        s->next = 0;
    } else {
        s->next = now + (250000000ull << s->failures);
        s->failures++;
    }
}
