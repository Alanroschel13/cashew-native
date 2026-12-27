// Opt-in controller. All deadlines are monotonic milliseconds, independent of FPS.
#pragma once
#include <stdint.h>
typedef struct {
    uint64_t due, since, calm, trial, hold;
    int target;
} scene_clock;

static inline int scene_due(scene_clock *s, uint64_t now, uint64_t frame, int target, int eligible) {
    if (!eligible || target != s->target || frame < s->since) {
        *s = (scene_clock){.target = target, .since = frame, .due = now + 500};
        return 0;
    }
    if (now < s->due) return 0;
    if (now - s->due > 1000) {
        s->calm = 0;
        s->since = frame;
        s->due = now + 500;
        return 0;
    }
    s->due = now + 500;
    return 1;
}

// A failed upgrade waits 40 seconds. A warm device can still step down.
static inline int scene_decide(scene_clock *s, uint64_t now, float ms, float budget, float ratio, int warm) {
    if (!(ms > 0)) { s->calm = 0; return 0; }
    if (ms > budget) {
        if (now < s->trial) s->hold = now + 40000;
        s->trial = s->calm = 0;
        return -1;
    }
    if (warm || now < s->hold || ms >= budget * ratio * ratio) {
        s->calm = 0;
        return 0;
    }
    if (!s->calm) s->calm = now;
    if (now - s->calm < 5000) return 0;
    s->calm = 0;
    s->trial = now + 5000;
    return 1;
}
