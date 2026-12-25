// BC textures on a device without BC (engine/gfx/vk_android/vka_bcdec.h): which conversion a switch value and a driver give, the substitute formats and their sizes, the
// converted bytes of known blocks, opaque BC1, zero blocks, and that converting rows in parts gives the bytes of converting them at once
#include "../../gfx/vk_android/vka_bcdec.h"
#include <stdio.h>
#include <stdlib.h>
static int g_bad;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); g_bad++; } } while (0)
static const VkFormat k_bc[] = {VK_FORMAT_BC1_RGB_UNORM_BLOCK, VK_FORMAT_BC1_RGBA_UNORM_BLOCK, VK_FORMAT_BC2_UNORM_BLOCK, VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_BC4_UNORM_BLOCK,
    VK_FORMAT_BC4_SNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_BC5_SNORM_BLOCK, VK_FORMAT_BC6H_UFLOAT_BLOCK, VK_FORMAT_BC6H_SFLOAT_BLOCK, VK_FORMAT_BC7_UNORM_BLOCK};
static uint32_t rnd(void) { static uint32_t s = 0x12345678; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
int main(void) {
    CHECK(vkbc_wanted(-1, 0) && !vkbc_wanted(-1, 1));   // auto: only what the driver lacks
    CHECK(!vkbc_wanted(0, 0) && !vkbc_wanted(0, 1) && vkbc_wanted(1, 1) && vkbc_wanted(2, 0) && !vkbc_wanted(2, 1));
    vkbc_sub o;
    CHECK(!vkbc_pick(VK_FORMAT_R8G8B8A8_UNORM, 0, &o) && !vkbc_pick(VK_FORMAT_ASTC_4x4_UNORM_BLOCK, 1, &o));
    CHECK(vkbc_pick(VK_FORMAT_BC1_RGB_SRGB_BLOCK, 0, &o) && o.vk == VK_FORMAT_R8G8B8A8_UNORM && o.bc == VKBC_RGB1 && o.hb == 64 && !o.blk);
    CHECK(vkbc_pick(VK_FORMAT_BC4_SNORM_BLOCK, 0, &o) && o.vk == VK_FORMAT_R8_SNORM && o.hb == 16);
    CHECK(vkbc_pick(VK_FORMAT_BC5_UNORM_BLOCK, 0, &o) && o.vk == VK_FORMAT_R8G8_UNORM && o.hb == 32);
    CHECK(vkbc_pick(VK_FORMAT_BC6H_SFLOAT_BLOCK, 1, &o) && o.vk == VK_FORMAT_R16G16B16A16_SFLOAT && o.hb == 128 && !o.blk);
    CHECK(vkbc_pick(VK_FORMAT_BC3_UNORM_BLOCK, 1, &o) && o.vk == VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK && o.hb == 16 && o.blk == 1);
    CHECK(vkbc_pick(VK_FORMAT_BC6H_UFLOAT_BLOCK, 1, &o) && o.vk == VK_FORMAT_B10G11R11_UFLOAT_PACK32 && o.hb == 64 && o.blk == 2);
    CHECK(vkbc_pick(VK_FORMAT_BC7_UNORM_BLOCK, 1, &o) && o.vk == VK_FORMAT_ASTC_4x4_UNORM_BLOCK && o.hb == 16 && o.blk == 1);
    // BC1, colour 0 pure red (0xF800) below colour 1 (0xFFFF), index 3 everywhere: transparent black with alpha, opaque without
    uint8_t b1[8] = {0x00, 0xF8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, px[64];
    vkbc_rows(1, 0, b1, 8, 1, 1, px); CHECK(px[0] == 0 && px[3] == 0 && px[63] == 0);
    vkbc_rows(VKBC_RGB1, 0, b1, 8, 1, 1, px); CHECK(px[0] == 0 && px[3] == 255 && px[63] == 255);
    memset(b1 + 4, 0, 4); vkbc_rows(1, 0, b1, 8, 1, 1, px); CHECK(px[0] == 255 && px[1] == 0 && px[2] == 0 && px[3] == 255);   // index 0: colour 0
    for (unsigned i = 0; i < sizeof k_bc / sizeof *k_bc; i++) for (int blk = 0; blk < 2; blk++) {
        CHECK(vkbc_pick(k_bc[i], blk, &o));
        size_t in = (size_t)bc_block_bytes(vkbc_dec_kind(o.bc)), bx = 7, rows = 9;
        // zero blocks
        uint8_t z[16] = {0}, zo[128]; vkbc_rows(o.bc, o.blk, z, in, 1, 1, zo);
        int any = 0; for (int k = 0; k < o.hb; k++) any |= zo[k];
        if (vkbc_zero_is_zero(o.bc, o.blk)) CHECK(!any); else if (!o.blk) CHECK(any);
        // in parts = at once, exactly rows * bx * hb bytes (heap blocks: ASan sees one past them)
        uint8_t *s = malloc(in * bx * rows), *a = malloc(o.hb * bx * rows), *b = malloc(o.hb * bx * rows);
        for (size_t k = 0; k < in * bx * rows; k++) s[k] = (uint8_t)rnd();
        vkbc_rows(o.bc, o.blk, s, in * bx, (uint32_t)bx, (uint32_t)rows, a);
        for (uint32_t y = 0; y < rows; y += 2) vkbc_rows(o.bc, o.blk, s + y * in * bx, in * bx, (uint32_t)bx, y + 2 < rows ? 2 : (uint32_t)rows - y, b + (size_t)y * o.hb * bx);
        CHECK(!memcmp(a, b, o.hb * bx * rows));
        free(s); free(a); free(b);
    }
    printf(g_bad ? "bcdec: %d FAILED\n" : "bcdec: formats, sizes, zero blocks and split conversion OK\n", g_bad);
    return g_bad != 0;
}
