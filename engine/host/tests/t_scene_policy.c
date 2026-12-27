// Portable regression checks, independent of the Android host and driver.
#include "../scene_clock.h"
#include "../../gfx/vk_android/vka_rate.h"
#include <assert.h>
int main(void) {
    vka_rate r = {0};
    assert(rate_due(&r, 60, 0));
    rate_result(&r, -1, 0);
    assert(!r.accepted && !rate_due(&r, 60, 1));
    assert(rate_due(&r, 60, 250000000));
    rate_result(&r, 0, 250000000);
    assert(r.accepted == 60 && !rate_due(&r, 60, 500000000));
    for (int i = 1; i <= 4; i++) {
        uint64_t now = i * 2000000000ull;
        assert(rate_due(&r, 30, now));
        rate_result(&r, -1, now);
        assert(r.accepted == 60);
    }
    assert(!rate_due(&r, 30, 12000000000ull));
    r = (vka_rate){0};
    assert(rate_due(&r, 30, 0));
    scene_clock s = {0};
    assert(!scene_due(&s, 0, 5, 60, 1));
    assert(!scene_due(&s, 499, 9, 60, 1));
    assert(scene_due(&s, 500, 10, 60, 1));
    assert(!scene_decide(&s, 500, -1, 14, .8f, 0));
    assert(scene_decide(&s, 1000, 15, 14, .8f, 0) == -1);
    for (int i = 1500; i <= 7500; i += 500) assert(!scene_decide(&s, i, 5, 14, .8f, 1));
    assert(!scene_decide(&s, 8000, 5, 14, .8f, 0));
    assert(scene_decide(&s, 13000, 5, 14, .8f, 0) == 1);
    assert(scene_decide(&s, 13500, 17, 14, .8f, 0) == -1);
    assert(!scene_decide(&s, 50000, 5, 14, .8f, 0) && !s.calm);
    assert(!scene_due(&s, 51000, 100, 60, 0));
    assert(!scene_due(&s, 51500, 110, 30, 1) && s.since == 110);
    return 0;
}
