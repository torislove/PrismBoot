#ifndef PRISM_ASSETS_H
#define PRISM_ASSETS_H

#include <stdint.h>

/*
 * Compact lossless PackBits-style byte-stream codec (PRZ1).
 * Header (16 bytes, little-endian):
 *   magic[4] = "PRZ1"
 *   uint32_t raw_size
 *   uint32_t comp_size
 *   uint32_t flags (0 = raw BGR/BGRA PackBits)
 * Control byte c:
 *   0..127   : literal run of (c + 1) bytes follow
 *   128..255 : repeat next single byte (257 - c) times
 */
#define PRZ1_HEADER_SIZE 16

static inline uint32_t prz1_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline int prz1_decompress(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap, uint32_t *out_len) {
    if (!src || !dst || src_len < PRZ1_HEADER_SIZE) return 0;
    if (src[0] != 'P' || src[1] != 'R' || src[2] != 'Z' || src[3] != '1') return 0;
    uint32_t raw_size = prz1_u32(src + 4);
    uint32_t comp_size = prz1_u32(src + 8);
    if (raw_size > dst_cap || PRZ1_HEADER_SIZE + comp_size > src_len) return 0;

    uint32_t si = PRZ1_HEADER_SIZE;
    uint32_t s_end = PRZ1_HEADER_SIZE + comp_size;
    uint32_t di = 0;

    while (si < s_end && di < raw_size) {
        uint8_t ctrl = src[si++];
        if (ctrl < 128) {
            uint32_t count = (uint32_t)ctrl + 1;
            if (si + count > s_end || di + count > raw_size) return 0;
            for (uint32_t i = 0; i < count; i++) dst[di++] = src[si++];
        } else {
            uint32_t count = 257u - (uint32_t)ctrl;
            if (si >= s_end || di + count > raw_size) return 0;
            uint8_t val = src[si++];
            for (uint32_t i = 0; i < count; i++) dst[di++] = val;
        }
    }
    if (di != raw_size) return 0;
    if (out_len) *out_len = di;
    return 1;
}

typedef struct {
    int32_t x, y, w, h;
} PrismRect;

static inline void prism_blend_pixel(uint8_t *dst_bgra, uint8_t b, uint8_t g, uint8_t r, uint8_t a) {
    if (a == 0) return;
    if (a == 255) {
        dst_bgra[0] = b;
        dst_bgra[1] = g;
        dst_bgra[2] = r;
        dst_bgra[3] = 255;
        return;
    }
    uint32_t inv = 255u - a;
    dst_bgra[0] = (uint8_t)((b * a + dst_bgra[0] * inv) / 255u);
    dst_bgra[1] = (uint8_t)((g * a + dst_bgra[1] * inv) / 255u);
    dst_bgra[2] = (uint8_t)((r * a + dst_bgra[2] * inv) / 255u);
    dst_bgra[3] = 255;
}

/* Smooth bilinear upscale with subtle Bayer dithering (zero gradient banding on 1080p/4K). */
static inline void prism_render_backdrop_rgb(
    const uint8_t *src_rgb, uint32_t sw, uint32_t sh,
    uint8_t *dst_bgrx, uint32_t dw, uint32_t dh
) {
    if (!src_rgb || !dst_bgrx || sw == 0 || sh == 0 || dw == 0 || dh == 0) return;
    static const int8_t bayer4[16] = {
        -4,  4, -2,  6,
         8,  0, 10,  2,
        -1,  7, -3,  5,
        11,  3,  9,  1,
    };
    for (uint32_t y = 0; y < dh; y++) {
        uint32_t sy_fp = (dh > 1) ? ((y * (sh - 1) * 256u) / (dh - 1)) : 0;
        uint32_t y0 = sy_fp >> 8;
        uint32_t y1 = (y0 + 1 < sh) ? y0 + 1 : y0;
        uint32_t fy = sy_fp & 255u;
        uint32_t ify = 256u - fy;
        const uint8_t *row0 = src_rgb + y0 * sw * 3;
        const uint8_t *row1 = src_rgb + y1 * sw * 3;
        uint8_t *out = dst_bgrx + y * dw * 4;
        uint32_t by = (y & 3u) << 2;
        for (uint32_t x = 0; x < dw; x++) {
            uint32_t sx_fp = (dw > 1) ? ((x * (sw - 1) * 256u) / (dw - 1)) : 0;
            uint32_t x0 = sx_fp >> 8;
            uint32_t x1 = (x0 + 1 < sw) ? x0 + 1 : x0;
            uint32_t fx = sx_fp & 255u;
            uint32_t ifx = 256u - fx;
            const uint8_t *p00 = row0 + x0 * 3;
            const uint8_t *p01 = row0 + x1 * 3;
            const uint8_t *p10 = row1 + x0 * 3;
            const uint8_t *p11 = row1 + x1 * 3;
            uint32_t w00 = ifx * ify, w01 = fx * ify, w10 = ifx * fy, w11 = fx * fy;
            int32_t d = (int32_t)bayer4[by | (x & 3u)] >> 1;
            int32_t rr = (int32_t)((p00[0] * w00 + p01[0] * w01 + p10[0] * w10 + p11[0] * w11) >> 16) + d;
            int32_t rg = (int32_t)((p00[1] * w00 + p01[1] * w01 + p10[1] * w10 + p11[1] * w11) >> 16) + d;
            int32_t rb = (int32_t)((p00[2] * w00 + p01[2] * w01 + p10[2] * w10 + p11[2] * w11) >> 16) + d;
            if (rr < 0) rr = 0; else if (rr > 255) rr = 255;
            if (rg < 0) rg = 0; else if (rg > 255) rg = 255;
            if (rb < 0) rb = 0; else if (rb > 255) rb = 255;
            out[x * 4 + 2] = (uint8_t)rr;
            out[x * 4 + 1] = (uint8_t)rg;
            out[x * 4 + 0] = (uint8_t)rb;
            out[x * 4 + 3] = 255;
        }
    }
}

/* Fill a rounded glass card rect with subtle edge highlight. */
static inline void prism_draw_glass_card(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
    int selected, int high_contrast, int unavailable
) {
    int32_t r = radius;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    for (int32_t py = 0; py < h; py++) {
        int32_t gy = y + py;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        for (int32_t px = 0; px < w; px++) {
            int32_t gx = x + px;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            int32_t dx = 0, dy = 0;
            if (px < r) dx = r - px;
            else if (px >= w - r) dx = px - (w - r - 1);
            if (py < r) dy = r - py;
            else if (py >= h - r) dy = py - (h - r - 1);
            int32_t d2 = dx * dx + dy * dy;
            if (d2 > r * r) continue;

            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            int border_w = selected ? 3 : 1;
            int is_border = (px < border_w || px >= w - border_w || py < border_w || py >= h - border_w ||
                             (dx > 0 && dy > 0 && d2 >= (r - border_w) * (r - border_w)));

            if (high_contrast) {
                if (is_border) {
                    dst[0] = selected ? 0 : 180;
                    dst[1] = selected ? 255 : 180;
                    dst[2] = selected ? 255 : 180;
                    dst[3] = 255;
                } else {
                    dst[0] = 0; dst[1] = 0; dst[2] = 0; dst[3] = 255;
                }
                continue;
            }
            if (is_border) {
                if (unavailable) prism_blend_pixel(dst, 120, 120, 140, 150);
                else if (selected) prism_blend_pixel(dst, 255, 244, 183, 240);
                else prism_blend_pixel(dst, 195, 165, 130, 135);
            } else {
                uint8_t alpha = unavailable ? 140 : (selected ? 115 : 155);
                prism_blend_pixel(dst, 49, 21, 9, alpha);
                if (py < h / 3) {
                    uint8_t spec = (uint8_t)(28 * (h / 3 - py) / (h / 3));
                    prism_blend_pixel(dst, 255, 235, 200, spec);
                }
            }
        }
    }
}

#endif /* PRISM_ASSETS_H */
