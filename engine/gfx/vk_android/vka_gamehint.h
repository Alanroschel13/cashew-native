// The game's own threads in a performance hint session of their own (DM_VK_ADPF_GAME, vka_perf.c). Pure rules, header only; engine/host/tests/t_android_gamehint.c tests them.
// The session of vka_perf.c holds the replay's threads and reports a frame's recording and GPU time, so it says "on time" while the game's threads are what runs late.
// Pokémon Sword on a Dimensity 8300: 55 of 77 frames over 42 ms without a new texture had the GPU done in under 33 ms and the acquire not waiting, with the strong cores near
// 1,900 of 3,200 MHz. X6 Native had the game's main thread and its job threads in the session, against 75 % of the frame
#ifndef VKA_GAMEHINT_H
#define VKA_GAMEHINT_H
#include <stdint.h>
#include <string.h>
enum { GH_MAX = 6 };
typedef struct { int tid; uint64_t ns; } gh_use;   // a thread's CPU time over the window

static inline int gh_pct(int v) { return v <= 0 ? 0 : v < 30 ? 30 : v > 100 ? 100 : v; }   // the target, % of the present period; 0 = off
// A guest thread by its name: hle_thread.c names them "0x<handle> <name>"
static inline int gh_guest(const char *comm) { return comm && comm[0] == '0' && comm[1] == 'x'; }
// The time the game's own work took: the presenting thread's time since its last present without its waits for the acquire, the present queue and GPU fences. 0 = none to report
// (a load or a pause: over 500 ms)
static inline uint64_t gh_work(uint64_t wall, uint64_t acquire, uint64_t queue, uint64_t fences) {
    uint64_t w = acquire + queue + fences;
    return wall > 500000000ull || wall <= w ? 0 : wall - w;
}
// 1 when at least half of the last 30 frames were over the target; then the count starts again
typedef struct { int n, over; } gh_late;
static inline int gh_late_step(gh_late *l, int over) { l->over += over != 0; if (++l->n < 30) return 0; int r = l->over * 2 >= l->n; l->n = l->over = 0; return r; }
// utime + stime of a /proc/<pid>/stat line in clock ticks, 0 when it does not read. The name in it may hold spaces and brackets: the fields are counted from its last ')'
static inline uint64_t gh_stat_ticks(const char *s) {
    const char *p = s ? strrchr(s, ')') : NULL; uint64_t v[2] = {0, 0};
    if (!p || p[1] != ' ') return 0;
    p += 2;   // field 3; utime and stime are 14 and 15
    for (int f = 3; f < 14; f++) { p = strchr(p, ' '); if (!p) return 0; p++; }
    for (int k = 0; k < 2; k++) { if (*p < '0' || *p > '9') return 0; while (*p >= '0' && *p <= '9') v[k] = v[k] * 10 + (uint64_t)(*p++ - '0'); if (*p == ' ') p++; }
    return v[0] + v[1];
}
// u[0..n) sorted by time, busiest first
static inline void gh_sort(gh_use *u, int n) { for (int i = 1; i < n; i++) { gh_use x = u[i]; int j = i; for (; j > 0 && u[j - 1].ns < x.ns; j--) u[j] = u[j - 1]; u[j] = x; } }
// The threads to have in the session: the presenting one, then the busy ones (guest threads only, busiest first) that ran at least 5 % of the window
static inline int gh_pick(int present, const gh_use *u, int n, uint64_t window, int *out) {
    int k = 0; if (present > 0) out[k++] = present;
    for (int i = 0; i < n && k < GH_MAX; i++) if (u[i].tid != present && u[i].ns >= window / 20) out[k++] = u[i].tid;
    return k;
}
static inline int gh_has(const int *t, int n, int tid) { for (int i = 0; i < n; i++) if (t[i] == tid) return 1; return 0; }
// The session changes only for a thread it lacks or one that ended: a thread that is quiet for a while stays
static inline int gh_changed(const int *now, int nnow, const int *want, int nwant, const int *alive, int nalive) {
    for (int i = 0; i < nwant; i++) if (!gh_has(now, nnow, want[i])) return 1;
    for (int i = 0; i < nnow; i++) if (!gh_has(alive, nalive, now[i])) return 1;
    return 0;
}
#endif
