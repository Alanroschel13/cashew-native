// The targets of a layered pass (DM_VK_LAYERED; vka_draw.c lay_next): whether a SetRenderTargets asks for another layer of what the open pass draws into
// A record holds its own copy of each texture object (nvn_record.c tex_snap), so two records of the same cube map have two pointers. Compared by pointer no face ever joined the
// face before it: Pokemon Sword kept its 217 passes of one draw a frame, and each cube was given up after 8 of them. The texture's Initialize serial says which it is, as the
// image table has it (vka_tex_get). Free of Vulkan. Tested by engine/host/tests/t_android_layer.c
#ifndef VKA_LAYER_H
#define VKA_LAYER_H
#include "../nvn/nvn_obj.h"

static inline int vkly_view_same(const view_t *a, const view_t *b) {   // field by field: the records' padding is not compared
    return a->set_levels == b->set_levels && a->set_layers == b->set_layers && a->set_format == b->set_format && (!a->set_levels || (a->base_level == b->base_level && a->nlevels == b->nlevels)) &&
           (!a->set_layers || (a->min_layer == b->min_layer && a->nlayers == b->nlayers)) && (!a->set_format || a->format == b->format);
}
static inline int vkly_rt_ok(const p_set_rt *rt, int has_rt) {   // colour target 0 alone, through a view of one layer
    if (!has_rt || rt->depth || rt->n < 1 || !rt->color[0] || !rt->has_cview[0] || !rt->cview[0].set_layers || rt->cview[0].nlayers != 1) return 0;
    for (int i = 1; i < rt->n && i < 8; i++) if (rt->color[i]) return 0;
    return 1;
}
// rt is another layer of the image, level and format of the layered pass open over open (texture serial ser, layers in the pass)
static inline int vkly_next(const p_set_rt *rt, int has_rt, const p_set_rt *open, uint64_t ser, uint32_t layers) {
    if (!vkly_rt_ok(rt, has_rt) || rt->n != open->n || !ser || rt->color[0]->serial != ser) return 0;
    view_t v = rt->cview[0]; v.min_layer = open->cview[0].min_layer;
    return rt->cview[0].min_layer < layers && rt->cview[0].min_layer != open->cview[0].min_layer && vkly_view_same(&v, &open->cview[0]);
}
#endif
