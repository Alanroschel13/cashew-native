// Mesh draws through compute: whether the replay looks ahead for mesh draws before a draw (vka_exec.c memu_before_draw). Before the game has recorded any mesh draw
// (nvn_record.c nvn_mesh_recorded) none can be ahead, and the walk only stopped at the next barrier not kept, dispatch or copy: 4 % of the replay thread in Tears of the
// Kingdom, which has none. DM_VK_MESH_SCAN_ALWAYS=1 (live): look ahead anyway, as before. Plain C: engine/host/tests/t_android_memuahead.c
#ifndef VKA_MEMU_AHEAD_H
#define VKA_MEMU_AHEAD_H
static inline int vka_memu_look_ahead(int memu_on, int mesh_recorded, int always) { return memu_on && (mesh_recorded || always); }
// Whether deferred uniform updates may stay deferred from one draw pass to the next (vka_draw.c vka_ub_carry; defer: DM_VK_COPY_DEFER). Mesh draws copy their records and
// run compute before a pass opens, so not once the game has recorded one. The device's side alone (mesh shaders, or their emulation, which is on wherever they are missing:
// every Mali) must not decide it: it did, so no Mali ever carried an update and Pokemon Sword's Wild Area paid two full barriers for each of its 217 cube face passes
static inline int vka_ub_carry_ok(int defer, int mesh_on, int memu_on, int mesh_recorded) { return defer >= 2 && !((mesh_on || memu_on) && mesh_recorded); }
#endif
