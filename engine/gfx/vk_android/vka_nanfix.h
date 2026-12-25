// Pixel shaders that never pass on a NaN or an infinity (DM_VK_NAN_FIX). On Arm's own Mali driver some shaders of Pokemon Scarlet and Violet give a NaN where the console gives a
// number, and one such texel in an HDR target grows into black dots or blocks as the bloom and the exposure read it (POCO X6 Pro, Mali-G615, driver r44p1: the sun, the waves,
// dotted clothes). The rewrite passes the values through NMax / NMin / NClamp: a NaN becomes 0, an infinity the limit, and every other value up to the limit is unchanged.
//   VKA_NANFIX_OUT  what is stored to a float output
//   VKA_NANFIX_TEX  what a texture read returns as floats, so a NaN another pass left in a target goes no further
// The limit is 65000, not half float's 65504: B10G11R11 has no finite value that large for 65504 to be rounded to on every driver.
// It is a workaround for the driver, and it changes shaders that keep integer bits in float targets on purpose (a bit pattern that reads as a NaN), so it can be turned off.
// After the X6 Native engine's spv_probe (GPL-3.0-or-later). Header only; engine/host/tests/t_android_nanfix.c tests it
#ifndef VKA_NANFIX_H
#define VKA_NANFIX_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { VKA_NANFIX_OUT = 1, VKA_NANFIX_TEX = 2 };
#define VKA_NANFIX_LIMIT 65000.0f
// DM_VK_NAN_FIX's value as a mask: 0 nothing, 1 the outputs, 2 the outputs and the texture reads
static inline unsigned vka_nanfix_mask(int sw) { return sw <= 0 ? 0 : sw == 1 ? VKA_NANFIX_OUT : VKA_NANFIX_OUT | VKA_NANFIX_TEX; }

// A malloc'd copy of a pixel shader's module (*out_nw words) with the fix, NULL when nothing in it takes one (or it is no module this reads: left as it is)
static inline uint32_t *vka_spv_nanfix(const uint32_t *w, size_t nw, unsigned mask, size_t *out_nw) {
    enum { ExtInstImport = 11, ExtInst = 12, TypeFloat = 22, TypeVector = 23, TypePointer = 32, Constant = 43, Function = 54, Variable = 59, Store = 62, AccessChain = 65,
           InBoundsAccessChain = 66, CompositeConstruct = 80, ImageSampleImplicitLod = 87, ImageGather = 96, FAdd = 129, NMin = 79, NMax = 80, NClamp = 81, Output = 3 };
    if (nw < 5 || w[0] != 0x07230203u || !mask || !w[3] || w[3] > 0x3fffffu) return NULL;
    uint32_t bound = w[3], glsl = 0, f32 = 0; size_t fn = 0, hits = 0;
    uint8_t *comps = calloc(bound, 1);                                      // float types: components (1..4)
    uint32_t *pointee = calloc(bound, 4), *stored = calloc(bound, 4), *o = NULL;   // Output pointer types: what they point to; output variables and chains into them: the same
    if (!comps || !pointee || !stored) goto out;
#define NF_STORE(x, n, op) ((mask & VKA_NANFIX_OUT) && (op) == Store && (n) >= 3 && (x)[1] < bound && stored[(x)[1]] && stored[(x)[1]] < bound && comps[stored[(x)[1]]])
#define NF_READ(x, n, op) ((mask & VKA_NANFIX_TEX) && (op) >= ImageSampleImplicitLod && (op) <= ImageGather && (n) >= 5 && (x)[1] < bound && comps[(x)[1]])
    for (size_t i = 5; i < nw;) {
        const uint32_t *x = w + i; uint32_t n = x[0] >> 16, op = x[0] & 0xffff;
        if (!n || n > nw - i) goto out;
        if (op == ExtInstImport && n == 6 && !memcmp(x + 2, "GLSL.std.450", 13)) glsl = x[1];
        else if (op == TypeFloat && n >= 3 && x[2] == 32 && x[1] < bound && !f32) comps[f32 = x[1]] = 1;
        else if (op == TypeVector && n == 4 && x[1] < bound && f32 && x[2] == f32 && x[3] >= 2 && x[3] <= 4) comps[x[1]] = (uint8_t)x[3];
        else if (op == TypePointer && n == 4 && x[1] < bound && x[2] == Output) pointee[x[1]] = x[3];
        else if (op == Variable && n >= 4 && x[1] < bound && x[2] < bound) stored[x[2]] = pointee[x[1]];
        else if ((op == AccessChain || op == InBoundsAccessChain) && n >= 4 && x[1] < bound && x[2] < bound && x[3] < bound && stored[x[3]]) stored[x[2]] = pointee[x[1]];
        else if (op == Function && !fn) fn = i;
        else if (fn) hits += NF_STORE(x, n, op) || NF_READ(x, n, op);
        i += n;
    }
    if (!hits || !glsl || !f32 || !fn || hits > (SIZE_MAX / 4 - nw - 16) / 64 || !(o = malloc(4 * (nw + 16 + hits * 64)))) goto out;   // (at most 47 words more a site)
    uint32_t next = bound, lo = next++, hi = next++, zero = next++; size_t k = 0;
    memcpy(o, w, 4 * fn); k = fn;
    const float lim[2] = {-VKA_NANFIX_LIMIT, VKA_NANFIX_LIMIT}; uint32_t bits[2]; memcpy(bits, lim, 8);
    const uint32_t c[12] = {4u << 16 | Constant, f32, lo, bits[0], 4u << 16 | Constant, f32, hi, bits[1], 4u << 16 | Constant, f32, zero, 0};
    memcpy(o + k, c, sizeof c); k += 12;
    for (size_t i = fn; i < nw;) {
        const uint32_t *x = w + i; uint32_t n = x[0] >> 16, op = x[0] & 0xffff; int st = NF_STORE(x, n, op), rd = !st && NF_READ(x, n, op);
        if (!st) { memcpy(o + k, x, 4 * n); if (rd) o[k + 2] = next; k += n; }   // (a read under a new id: its own is the fixed value's)
        if (st || rd) {
            uint32_t ty = st ? stored[x[1]] : x[1], in = st ? x[2] : next++, res = st ? next++ : x[2], nc = comps[ty], v[3] = {zero, lo, hi};
            if (nc > 1) for (int q = 0; q < 3; q++) {
                o[k++] = (3u + nc) << 16 | CompositeConstruct; o[k++] = ty; o[k++] = next; for (uint32_t j = 0; j < nc; j++) o[k++] = v[q];
                v[q] = next++;
            }
            uint32_t a = next++, b = next++, s = next++;   // max(v, 0) + min(v, 0): v, or 0 for a NaN, which NMax and NMin pass over
            const uint32_t f[27] = {7u << 16 | ExtInst, ty, a, glsl, NMax, in, v[0], 7u << 16 | ExtInst, ty, b, glsl, NMin, in, v[0], 5u << 16 | FAdd, ty, s, a, b,
                                    8u << 16 | ExtInst, ty, res, glsl, NClamp, s, v[1], v[2]};
            memcpy(o + k, f, sizeof f); k += 27;
            if (st) { memcpy(o + k, x, 4 * n); o[k + 2] = res; k += n; }
        }
        i += n;
    }
    o[3] = next; *out_nw = k;
out:
    free(comps); free(pointee); free(stored);
#undef NF_STORE
#undef NF_READ
    return o;
}
#endif
