// BC textures on a device that samples none of the BC formats. Arm's driver for Mali reports textureCompressionBC 0, and nearly every Switch game keeps its pictures in BC1 to
// BC7. Such a texture's image is made in another format, and its blocks are converted on the CPU whenever they are uploaded:
//   DM_VK_BC_DECODE unset or -1   only the formats the driver does not sample, to plain texels: BC1, BC2, BC3 and BC7 to RGBA8, BC4 to R8, BC5 to RG8, BC6H to RGBA16F
//                   0             never: the texture has no image, as before
//                   1             every BC format, also where the driver samples it (to compare)
//                   2             formats the driver does not sample, to ETC2, EAC and ASTC 4x4 blocks: BC's size or twice it, but a slower conversion that loses a little quality
// Plain texels take 2 (BC4, BC5) to 8 (BC1) times the memory. What cannot work on a converted image: a GPU block encoder's passes (DM_VK_BC_RT), sparse residency (dense images
// instead) and copies from the image into a buffer. Each is logged once.
// The decoder and the encoders come from the Galar Native / X6 Native engine (GPL-3.0-or-later; ../tex/bc_decode.c, ../tex/etc_encode.c).
// Header only; engine/host/tests/t_android_bcdec.c tests it
#ifndef VKA_BCDEC_H
#define VKA_BCDEC_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <vulkan/vulkan_core.h>
#include "../tex/bc_decode.h"
#include "../tex/etc_encode.h"

enum { VKBC_RGB1 = 8 };   // BC1 without alpha: BC1's blocks with every texel opaque (the other kinds are bc_decode.h's)
typedef struct { VkFormat vk; int8_t bc; uint8_t hb, blk; } vkbc_sub;   // as vka_fmt's vk, bc, hb and hblk

static inline int vkbc_wanted(int sw, int native) { return sw == 1 || (sw != 0 && !native); }
static inline int vkbc_dec_kind(int bc) { return bc == VKBC_RGB1 ? 1 : bc; }
static inline int vkbc_kind(VkFormat f) {
    switch (f) {
    case VK_FORMAT_BC1_RGB_UNORM_BLOCK: case VK_FORMAT_BC1_RGB_SRGB_BLOCK: return VKBC_RGB1;
    case VK_FORMAT_BC1_RGBA_UNORM_BLOCK: case VK_FORMAT_BC1_RGBA_SRGB_BLOCK: return 1;
    case VK_FORMAT_BC2_UNORM_BLOCK: case VK_FORMAT_BC2_SRGB_BLOCK: return 2;
    case VK_FORMAT_BC3_UNORM_BLOCK: case VK_FORMAT_BC3_SRGB_BLOCK: return 3;
    case VK_FORMAT_BC4_UNORM_BLOCK: return 4; case VK_FORMAT_BC4_SNORM_BLOCK: return -4;
    case VK_FORMAT_BC5_UNORM_BLOCK: return 5; case VK_FORMAT_BC5_SNORM_BLOCK: return -5;
    case VK_FORMAT_BC6H_UFLOAT_BLOCK: return 6; case VK_FORMAT_BC6H_SFLOAT_BLOCK: return -6;
    case VK_FORMAT_BC7_UNORM_BLOCK: case VK_FORMAT_BC7_SRGB_BLOCK: return 7;
    default: return 0;
    }
}
// What a BC format is kept as (blocks: ETC2 / EAC / ASTC where there is one). The UNORM format also for an sRGB texture, as vka_fmt.vk. 0 = not a BC format
static inline int vkbc_pick(VkFormat f, int blocks, vkbc_sub *o) {
    int k = vkbc_kind(f), dk = vkbc_dec_kind(k); if (!k) return 0;
    // (BC1's punch-through alpha goes to ETC2 RGBA8 with it; BC6H to B10G11R11 texels, unsigned only)
    if (blocks && bc_transcode_vk(dk, 0, 1)) {
        int b = bc_transcode_blocks(dk);
        *o = (vkbc_sub){(VkFormat)bc_transcode_vk(dk, 0, 1), (int8_t)k, (uint8_t)(bc_transcode_bytes(dk) * (b ? 1 : 16)), (uint8_t)(b ? 1 : 2)}; return 1;
    }
    VkFormat v = VK_FORMAT_R8G8B8A8_UNORM;
    switch (dk) { case 4: v = VK_FORMAT_R8_UNORM; break; case -4: v = VK_FORMAT_R8_SNORM; break; case 5: v = VK_FORMAT_R8G8_UNORM; break; case -5: v = VK_FORMAT_R8G8_SNORM; break;
                  case 6: case -6: v = VK_FORMAT_R16G16B16A16_SFLOAT; break; default: break; }
    *o = (vkbc_sub){v, (int8_t)k, (uint8_t)(bc_texel_bytes(dk) * 16), 0};
    return 1;
}
// A block of zero bytes is zero texels in the converted format too (BC1's is opaque black, BC6H has alpha 1, and an ETC2 block of zeros is no block of zero texels)
static inline int vkbc_zero_is_zero(int bc, int blk) { return !blk && bc != 1 && bc != VKBC_RGB1 && bc != 6 && bc != -6; }
// rows block rows of bx blocks (src_pitch bytes apart) into out: rows * bx * hb bytes, tightly packed (texel rows of bx * hb / 4 bytes, or block rows of bx * hb)
static inline void vkbc_rows(int bc, int blk, const uint8_t *src, size_t src_pitch, uint32_t bx, uint32_t rows, uint8_t *out) {
    int k = vkbc_dec_kind(bc), w = (int)bx * 4, h = (int)rows * 4;
    if (!blk) {
        size_t tp = (size_t)w * (size_t)bc_texel_bytes(k);
        bc_decode_image(k, src, src_pitch, w, h, out, tp);
        if (bc == VKBC_RGB1) for (size_t i = 3; i < tp * (size_t)h; i += 4) out[i] = 255;
        return;
    }
    size_t op = (size_t)(blk == 1 ? bx : (uint32_t)w) * (size_t)bc_transcode_bytes(k);
    if (bc != VKBC_RGB1) { bc_transcode_image(k, src, src_pitch, w, h, out, op); return; }
    for (uint32_t y = 0; y < rows; y++) for (uint32_t x = 0; x < bx; x++) {   // opaque: the alpha block is one of 255s
        static const uint8_t opaque[16] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
        uint8_t *o = out + (size_t)y * op + (size_t)x * 16;
        bc_transcode_image(1, src + (size_t)y * src_pitch + (size_t)x * 8, 8, 4, 4, o, 16); eac_encode_a8(opaque, o);
    }
}
#endif
