// Thread placement (app/src/main/cpp/cpu_place.h): the fast and strong cores of real chips' sysfs values, with and without capacities, and with parked cores
#include "../../../app/src/main/cpp/cpu_place.h"
#include <stdio.h>
static int g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); g_bad++; } } while (0)
int main(void) {
    uint64_t f, m;
    cpu_fact d8300[8] = {{2200000, 221, 1}, {2200000, 221, 1}, {2200000, 221, 1}, {2200000, 221, 1}, {3200000, 996, 1}, {3200000, 996, 1}, {3200000, 996, 1}, {3350000, 1024, 1}};
    CHECK(cpu_place(d8300, 8, 1, &f, &m) && f == 0x80 && m == 0x70);
    cpu_place_share(&f, &m); CHECK(f == 0xF0 && m == 0xF0);
    d8300[5].khz = d8300[6].khz = 0; d8300[6].online = 0;   // parked: their capacity still says what they are
    CHECK(cpu_place(d8300, 8, 1, &f, &m) && f == 0x80 && m == 0x70);
    CHECK(cpu_place(d8300, 8, 0, &f, &m) && f == 0x80 && m == 0x10);   // by clocks alone, as before
    cpu_fact fastsmall[4] = {{3000000, 300, 1}, {3000000, 300, 1}, {3200000, 1000, 1}, {3200000, 1000, 1}};   // small cores near the top clock
    CHECK(cpu_place(fastsmall, 4, 1, &f, &m) && f == 0xC && m == 0xC);
    CHECK(cpu_place(fastsmall, 4, 0, &f, &m) && f == 0xC && m == 0x3);
    cpu_fact nocap[4] = {{1800000, 0, 1}, {1800000, 0, 1}, {2800000, 0, 1}, {0, 0, 1}};
    CHECK(cpu_place(nocap, 4, 1, &f, &m) && f == 0x4 && m == 0x8);   // online, clock unreadable: strong
    nocap[3].online = 0; CHECK(cpu_place(nocap, 4, 1, &f, &m) && f == 0x4 && m == 0x4);
    cpu_fact none[2] = {{0, 1024, 1}, {0, 1024, 1}}; CHECK(!cpu_place(none, 2, 1, &f, &m));
    CHECK(cpu_place(d8300, 8, 1, &f, &m) && cpu_place_small(8, f, m) == 0x0F);
    CHECK(!cpu_place_small(2, 1, 2) && cpu_place_small(64, 1, 0) == ~1ull);
    CHECK(cpu_place_ui(10, 10, "oid.cashew:game") && cpu_place_ui(11, 10, "RenderThread") && cpu_place_ui(12, 10, "hwuiTask1") && !cpu_place_ui(13, 10, "vk-present") && !cpu_place_ui(14, 10, "0x1001 main thr"));
    printf(g_bad ? "cpuplace: %d FAILED\n" : "cpuplace: OK\n", g_bad);
    return g_bad != 0;
}
