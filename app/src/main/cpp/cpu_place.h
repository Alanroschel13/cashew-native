// Which cores the game's busiest threads go to (nxlaunch.c Native.pinThreads). Pure rules over what sysfs says of each core; engine/host/tests/t_android_cpuplace.c tests them.
//   fast  the cores at the top clock (the replay thread)
//   mid   the other strong cores (the command encoder and the game's threads); without any, the same as fast
// Strong: at least 60 % of the strongest core's capacity (cpu_capacity: the scheduler's own measure, which counts the core's design as well as its clock). A small core clocked
// near the big ones is told apart by it: a Dimensity 8300 has Cortex-A510 cores (capacity 221) beside A715 ones (996 and 1024). Where the kernel gives no capacity: at least
// 75 % of the top clock, as before. A core whose clock cannot be read (core control has it parked when the game starts) counts by its capacity, or as strong when it is online
#ifndef CPU_PLACE_H
#define CPU_PLACE_H
#include <stdint.h>
typedef struct { long khz, cap; int online; } cpu_fact;   // 0: not known
// Bits of the cores in *fast and *mid (at most 64); 0 = no clock known at all: leave the scheduler alone. use_cap 0: by clocks alone (DM_CPU_NO_LITTLE=0)
static inline int cpu_place(const cpu_fact *c, int n, int use_cap, uint64_t *fast, uint64_t *mid) {
    long top = 0, cap = 0; *fast = *mid = 0; if (n > 64) n = 64;
    for (int i = 0; i < n; i++) { if (c[i].khz > top) top = c[i].khz; if (use_cap && c[i].cap > cap) cap = c[i].cap; }
    if (!top) return 0;
    for (int i = 0; i < n; i++) {
        int strong = cap && c[i].cap ? c[i].cap * 100 >= cap * 60 : c[i].khz ? c[i].khz * 4 >= top * 3 : use_cap && c[i].online;
        if (c[i].khz == top && (!cap || !c[i].cap || strong)) *fast |= 1ull << i; else if (strong) *mid |= 1ull << i;
    }
    if (!*fast) { *fast = *mid; }
    if (!*mid) *mid = *fast;
    return 1;
}
// DM_CPU_GAME_STRONG=1: the replay, the encoder and the game share every strong core, the fastest too. A game whose own threads are what runs late (Pokémon Sword: three busy
// ones and the encoder on three cores, beside a fastest core the replay used for 6 of 33 ms) gets one core more
static inline void cpu_place_share(uint64_t *fast, uint64_t *mid) { *fast = *mid = *fast | *mid; }
#endif
