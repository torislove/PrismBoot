#ifndef PRISM_GLASS_H
#define PRISM_GLASS_H

#include <stdint.h>
#include "prism_assets.h"

/*
 * PrismBoot v0.3 Solid Optical 3D Liquid-Glass Engine + Anti-Aliased Lato Renderer.
 * Supports:
 * - Pre-baked frosted card surfaces (blazing 60 Hz animation with zero per-frame blur!)
 * - Lightweight additive specular sheen sweep pass
 * - Crisp thick optical glass rims & seamless quadratic drop shadows/halos
 * - Pure freestanding C — zero external libraries.
 */

typedef struct {
    int8_t   x_off;
    int8_t   y_off;
    uint8_t  w;
    uint8_t  h;
    uint8_t  advance;
    uint8_t  pad;
    uint16_t offset;
} PrismGlyph;

typedef struct {
    const uint8_t    *base;
    uint16_t          line_height;
    uint16_t          glyph_count;
    const PrismGlyph *glyphs;
    const uint8_t    *pixels;
} PrismAAFont;

static inline int prism_aa_font_init(PrismAAFont *f, const uint8_t *blob, uint32_t len) {
    if (!f || !blob || len < 8 + 95 * 8) return 0;
    if (blob[0] != 'P' || blob[1] != 'A' || blob[2] != 'F' || blob[3] != '1') return 0;
    f->base = blob;
    f->line_height = (uint16_t)(blob[4] | (blob[5] << 8));
    f->glyph_count = (uint16_t)(blob[6] | (blob[7] << 8));
    if (f->glyph_count != 95) return 0;
    f->glyphs = (const PrismGlyph *)(blob + 8);
    f->pixels = blob + 8 + 95 * 8;
    return 1;
}

static inline int32_t prism_aa_width(const PrismAAFont *f, const char *s) {
    if (!f || !s) return 0;
    int32_t w = 0;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 126) c = '?';
        w += f->glyphs[c - 32].advance;
    }
    return w;
}

static inline void prism_aa_draw(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    const PrismAAFont *f,
    int32_t x, int32_t y, const char *s,
    uint8_t r, uint8_t g, uint8_t b, uint8_t alpha_scale
) {
    if (!f || !s || !fb) return;
    int32_t cx = x;
    while (*s) {
        unsigned char c = (unsigned char)*s++;
        if (c < 32 || c > 126) c = '?';
        const PrismGlyph *gl = &f->glyphs[c - 32];
        const uint8_t *src = f->pixels + gl->offset;
        for (uint32_t row = 0; row < gl->h; row++) {
            int32_t gy = y + gl->y_off + (int32_t)row;
            if (gy < 0 || gy >= (int32_t)fh) continue;
            for (uint32_t col = 0; col < gl->w; col++) {
                uint8_t a = src[row * gl->w + col];
                if (a == 0) continue;
                int32_t gx = cx + gl->x_off + (int32_t)col;
                if (gx < 0 || gx >= (int32_t)fw) continue;
                uint8_t eff = (alpha_scale == 255) ? a : (uint8_t)((a * alpha_scale) / 255u);
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                prism_blend_pixel(dst, b, g, r, eff);
            }
        }
        cx += gl->advance;
    }
}

/* Smooth anti-aliased rounded rectangle coverage (0..255). */
static inline uint8_t prism_rounded_mask(int32_t px, int32_t py, int32_t w, int32_t h, int32_t r) {
    int32_t dx = 0, dy = 0;
    if (px < r) dx = r - px;
    else if (px >= w - r) dx = px - (w - r - 1);
    if (py < r) dy = r - py;
    else if (py >= h - r) dy = py - (h - r - 1);
    if (dx == 0 && dy == 0) return 255;
    int32_t d2 = dx * dx + dy * dy;
    int32_t r2 = r * r;
    int32_t ro2 = (r + 1) * (r + 1);
    if (d2 <= r2) return 255;
    if (d2 >= ro2) return 0;
    return (uint8_t)((ro2 - d2) * 255 / (ro2 - r2));
}

static inline void prism_draw_pill(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t x, int32_t y, int32_t w, int32_t h,
    uint8_t fr, uint8_t fg, uint8_t fb_col, uint8_t fill_a,
    uint8_t br, uint8_t bg, uint8_t bb, uint8_t border_a
) {
    int32_t r = h / 2;
    for (int32_t py = 0; py < h; py++) {
        int32_t gy = y + py;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        for (int32_t px = 0; px < w; px++) {
            int32_t gx = x + px;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            uint8_t m = prism_rounded_mask(px, py, w, h, r);
            if (m == 0) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            int32_t dx = 0, dy = 0;
            if (px < r) dx = r - px;
            else if (px >= w - r) dx = px - (w - r - 1);
            if (py < r) dy = r - py;
            else if (py >= h - r) dy = py - (h - r - 1);
            int is_border = (px == 0 || px == w - 1 || py == 0 || py == h - 1 ||
                             (dx * dx + dy * dy >= (r - 1) * (r - 1)));
            if (is_border) {
                prism_blend_pixel(dst, bb, bg, br, (uint8_t)((border_a * m) / 255u));
            } else {
                prism_blend_pixel(dst, fb_col, fg, fr, (uint8_t)((fill_a * m) / 255u));
                if (py < h / 2 && fill_a < 235) {
                    uint8_t sp = (uint8_t)((32 * (h / 2 - py) / (h / 2)) * m / 255u);
                    prism_blend_pixel(dst, 255, 248, 236, sp);
                }
            }
        }
    }
}

/*
 * Heavy high-quality bake of a solid optical 3D Liquid-Glass card (called ONCE on change).
 * Produces jewel-like thick translucent glass with frosted backdrop refraction,
 * crisp outer/inner specular rims, and seamless quadratic halo/drop shadow.
 */
static inline void prism_draw_liquid_card(
    uint8_t *fb, const uint8_t *bg_cache, uint32_t fw, uint32_t fh,
    int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
    uint8_t accent_r, uint8_t accent_g, uint8_t accent_b,
    int selected, int high_contrast, int unavailable,
    int32_t sheen_phase /* <0 disables baked sheen so runtime overlay sweeps at 60 FPS! */
) {
    if (!high_contrast) {
        int32_t halo_r = 28;
        int32_t shad_r = 22;
        int32_t sh_off_y = selected ? 14 : 9;
        int32_t pad_x = 34;
        int32_t pad_t = 34;
        int32_t pad_b = sh_off_y + shad_r + 6;
        for (int32_t py = -pad_t; py < h + pad_b; py++) {
            int32_t gy = y + py;
            if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = -pad_x; px < w + pad_x; px++) {
                int32_t gx = x + px;
                if (gx < 0 || gx >= (int32_t)fw) continue;
                int32_t ix = (px < radius) ? radius : ((px >= w - radius) ? (w - radius - 1) : px);
                int32_t iy = (py < radius) ? radius : ((py >= h - radius) ? (h - radius - 1) : py);
                int32_t ex = px - ix, ey = py - iy;
                int32_t edist2 = ex * ex + ey * ey;
                if (edist2 <= radius * radius) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;

                if (selected) {
                    int32_t outer = radius + halo_r;
                    if (edist2 < outer * outer) {
                        int32_t max_d = outer * outer - radius * radius;
                        int32_t rem = outer * outer - edist2;
                        int32_t norm = rem * 255 / max_d;
                        uint8_t ga = (uint8_t)((norm * norm * 78) / (255 * 255));
                        if (ga > 0) prism_blend_pixel(dst, accent_b, accent_g, accent_r, ga);
                    }
                }
                int32_t sy = py - sh_off_y;
                int32_t siy = (sy < radius) ? radius : ((sy >= h - radius) ? (h - radius - 1) : sy);
                int32_t sey = sy - siy;
                int32_t sdist2 = ex * ex + sey * sey;
                int32_t s_outer = radius + shad_r;
                if (sdist2 < s_outer * s_outer && sdist2 > (radius - 4) * (radius - 4)) {
                    int32_t s_inner = radius > 4 ? radius - 4 : 0;
                    int32_t max_sd = s_outer * s_outer - s_inner * s_inner;
                    int32_t srem = s_outer * s_outer - sdist2;
                    int32_t snorm = srem * 255 / max_sd;
                    uint8_t sa = (uint8_t)((snorm * snorm * (selected ? 130 : 92)) / (255 * 255));
                    if (sa > 0) prism_blend_pixel(dst, 5, 2, 1, sa);
                }
            }
        }
    }

    int32_t sheen_cx = (sheen_phase >= 0) ? (-w / 2 + ((w * 2) * sheen_phase) / 1000) : -99999;
    for (int32_t py = 0; py < h; py++) {
        int32_t gy = y + py;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        for (int32_t px = 0; px < w; px++) {
            int32_t gx = x + px;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            uint8_t mask = prism_rounded_mask(px, py, w, h, radius);
            if (mask == 0) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;

            if (high_contrast) {
                int32_t dx = 0, dy = 0;
                if (px < radius) dx = radius - px;
                else if (px >= w - radius) dx = px - (w - radius - 1);
                if (py < radius) dy = radius - py;
                else if (py >= h - radius) dy = py - (h - radius - 1);
                int bw = selected ? 4 : 2;
                int border = (px < bw || px >= w - bw || py < bw || py >= h - bw ||
                              (dx * dx + dy * dy >= (radius - bw) * (radius - bw)));
                if (border) {
                    dst[0] = selected ? 0 : 195; dst[1] = selected ? 255 : 195;
                    dst[2] = selected ? 255 : 195; dst[3] = 255;
                } else {
                    dst[0] = 6; dst[1] = 6; dst[2] = 6; dst[3] = 255;
                }
                continue;
            }

            /* 9-tap frosted optical blur from backdrop (ultra-smooth solid glass!) */
            int32_t sx0 = gx - 12; if (sx0 < 0) sx0 = 0;
            int32_t sx1 = gx + 12; if (sx1 >= (int32_t)fw) sx1 = (int32_t)fw - 1;
            int32_t sy0 = gy - 12; if (sy0 < 0) sy0 = 0;
            int32_t sy1 = gy + 12; if (sy1 >= (int32_t)fh) sy1 = (int32_t)fh - 1;
            const uint8_t *p0 = bg_cache + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            const uint8_t *p1 = bg_cache + ((uint32_t)gy * fw + (uint32_t)sx0) * 4;
            const uint8_t *p2 = bg_cache + ((uint32_t)gy * fw + (uint32_t)sx1) * 4;
            const uint8_t *p3 = bg_cache + ((uint32_t)sy0 * fw + (uint32_t)gx) * 4;
            const uint8_t *p4 = bg_cache + ((uint32_t)sy1 * fw + (uint32_t)gx) * 4;
            const uint8_t *p5 = bg_cache + ((uint32_t)sy0 * fw + (uint32_t)sx0) * 4;
            const uint8_t *p6 = bg_cache + ((uint32_t)sy0 * fw + (uint32_t)sx1) * 4;
            const uint8_t *p7 = bg_cache + ((uint32_t)sy1 * fw + (uint32_t)sx0) * 4;
            const uint8_t *p8 = bg_cache + ((uint32_t)sy1 * fw + (uint32_t)sx1) * 4;
            uint32_t rb = (p0[0]*2 + p1[0] + p2[0] + p3[0] + p4[0] + p5[0] + p6[0] + p7[0] + p8[0]) / 10u;
            uint32_t rg = (p0[1]*2 + p1[1] + p2[1] + p3[1] + p4[1] + p5[1] + p6[1] + p7[1] + p8[1]) / 10u;
            uint32_t rr = (p0[2]*2 + p1[2] + p2[2] + p3[2] + p4[2] + p5[2] + p6[2] + p7[2] + p8[2]) / 10u;

            /* Richer solid frosted density (deep obsidian sapphire glass!) */
            uint8_t base_a = unavailable ? 185 : (selected ? 128 : 168);
            uint32_t mix_b = (rb * (255u - base_a) + 52u * base_a) / 255u;
            uint32_t mix_g = (rg * (255u - base_a) + 26u * base_a) / 255u;
            uint32_t mix_r = (rr * (255u - base_a) + 14u * base_a) / 255u;

            /* Subtle top-edge caustic highlight */
            int32_t top_gl = (py < h / 3) ? ((h / 3 - py) * (selected ? 54 : 30) / (h / 3)) : 0;
            mix_r += (uint32_t)top_gl;
            mix_g += (uint32_t)top_gl;
            mix_b += (uint32_t)((top_gl * 116) / 100);

            if (selected && sheen_phase >= 0) {
                int32_t diag = px + py / 2 - sheen_cx;
                if (diag < 0) diag = -diag;
                if (diag < 58) {
                    uint32_t sh = (uint32_t)((58 - diag) * 58 / 58);
                    mix_r += sh; mix_g += sh; mix_b += (sh * 112u) / 100u;
                }
            }

            /* Crisp brand glow from bottom edge */
            if (!unavailable && py > h / 2) {
                uint32_t ba = (uint32_t)((py - h / 2) * (selected ? 58 : 22) / (h / 2));
                mix_r = (mix_r * (255u - ba) + accent_r * ba) / 255u;
                mix_g = (mix_g * (255u - ba) + accent_g * ba) / 255u;
                mix_b = (mix_b * (255u - ba) + accent_b * ba) / 255u;
            }
            if (mix_r > 255) mix_r = 255;
            if (mix_g > 255) mix_g = 255;
            if (mix_b > 255) mix_b = 255;

            /* Solid crisp 3D double-bevel rim */
            int32_t dx = 0, dy = 0;
            if (px < radius) dx = radius - px;
            else if (px >= w - radius) dx = px - (w - radius - 1);
            if (py < radius) dy = radius - py;
            else if (py >= h - radius) dy = py - (h - radius - 1);
            int32_t d2 = dx * dx + dy * dy;
            int32_t bw = selected ? 3 : 2;
            int is_outer = (px < bw || px >= w - bw || py < bw || py >= h - bw ||
                            (dx > 0 && dy > 0 && d2 >= (radius - bw) * (radius - bw)));
            int is_bevel = (py == bw || px == bw);

            uint8_t fr = (uint8_t)mix_r, fg = (uint8_t)mix_g, fbv = (uint8_t)mix_b;
            if (is_outer) {
                if (unavailable) { fr = 132; fg = 138; fbv = 154; }
                else if (selected) {
                    uint32_t t = (uint32_t)((px + py) * 190 / (w + h));
                    fr = (uint8_t)((252u * (255u - t) + accent_r * t) / 255u);
                    fg = (uint8_t)((255u * (255u - t) + accent_g * t) / 255u);
                    fbv = (uint8_t)((255u * (255u - t) + accent_b * t) / 255u);
                } else {
                    fr = 172; fg = 198; fbv = 232;
                }
            } else if (is_bevel) {
                uint8_t ba = selected ? 185 : 85;
                fr = (uint8_t)((fr * (255u - ba) + 255u * ba) / 255u);
                fg = (uint8_t)((fg * (255u - ba) + 255u * ba) / 255u);
                fbv = (uint8_t)((fbv * (255u - ba) + 255u * ba) / 255u);
            }
            prism_blend_pixel(dst, fbv, fg, fr, mask);
        }
    }
}

/* Lightweight additive specular sheen streak overlay (runs in microseconds at 60 Hz!). */
static inline void prism_apply_fast_sheen(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
    int32_t sheen_phase /* 0..1000 */
) {
    int32_t cx = -w / 2 + ((w * 2) * sheen_phase) / 1000;
    for (int32_t py = 4; py < h - 4; py++) {
        int32_t gy = y + py;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        int32_t base = cx - py / 2;
        int32_t px0 = base - 46; if (px0 < 4) px0 = 4;
        int32_t px1 = base + 46; if (px1 > w - 4) px1 = w - 4;
        for (int32_t px = px0; px < px1; px++) {
            int32_t gx = x + px;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            if (prism_rounded_mask(px, py, w, h, radius) < 200) continue;
            int32_t dist = px - base; if (dist < 0) dist = -dist;
            int32_t boost = (46 - dist) * 44 / 46;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            uint32_t b = dst[0] + (uint32_t)((boost * 114) / 100);
            uint32_t g = dst[1] + (uint32_t)boost;
            uint32_t r = dst[2] + (uint32_t)boost;
            dst[0] = (uint8_t)(b > 255 ? 255 : b);
            dst[1] = (uint8_t)(g > 255 ? 255 : g);
            dst[2] = (uint8_t)(r > 255 ? 255 : r);
        }
    }
}

/* Draw animated flowing Indian tricolor ribbon (pure integer math, 60 Hz dirty-rect friendly). */
static inline void prism_draw_tricolor_bar(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t y0, int32_t h, int32_t phase /* 0..1000 */
) {
    if (fw == 0 || fh == 0 || h <= 0) return;
    int32_t shift = (phase * (int32_t)fw) / 1000;
    for (int32_t px = 0; px < (int32_t)fw; px++) {
        uint32_t pos = (uint32_t)((px + shift) % (int32_t)fw) * 3000U / fw;
        uint8_t r, g, b;
        if (pos < 1000U) {
            /* Saffron (#FF9933) -> White (#FFFFFF) */
            uint32_t t = pos;
            r = 255;
            g = (uint8_t)(153 + ((255 - 153) * t) / 1000U);
            b = (uint8_t)(51 + ((255 - 51) * t) / 1000U);
        } else if (pos < 2000U) {
            /* White (#FFFFFF) -> India Green (#138808) */
            uint32_t t = pos - 1000U;
            r = (uint8_t)(255 - ((255 - 19) * t) / 1000U);
            g = (uint8_t)(255 - ((255 - 136) * t) / 1000U);
            b = (uint8_t)(255 - ((255 - 8) * t) / 1000U);
        } else {
            /* India Green (#138808) -> Saffron (#FF9933) */
            uint32_t t = pos - 2000U;
            r = (uint8_t)(19 + ((255 - 19) * t) / 1000U);
            g = (uint8_t)(136 + ((153 - 136) * t) / 1000U);
            b = (uint8_t)(8 + ((51 - 8) * t) / 1000U);
        }
        for (int32_t dy = 0; dy < h; dy++) {
            int32_t gy = y0 + dy;
            if (gy < 0 || gy >= (int32_t)fh) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)px) * 4;
            dst[0] = b; dst[1] = g; dst[2] = r; dst[3] = 255;
        }
    }
}

/* Draw glowing vector PrismBoot logo mark. */
static inline void prism_draw_logo(uint8_t *fb, uint32_t fw, uint32_t fh, int32_t cx, int32_t cy, int32_t sz) {
    int32_t gr = sz + 14;
    for (int32_t dy = -gr; dy <= gr; dy++) {
        int32_t gy = cy + dy;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        for (int32_t dx = -gr; dx <= gr; dx++) {
            int32_t gx = cx + dx;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            int32_t d2 = dx * dx + dy * dy;
            if (d2 >= gr * gr) continue;
            int32_t rem = gr * gr - d2;
            uint8_t ga = (uint8_t)((rem * 48) / (gr * gr));
            if (ga > 0) prism_blend_pixel(fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4, 255, 226, 118, ga);
        }
    }
    for (int32_t dy = -sz; dy <= sz; dy++) {
        int32_t gy = cy + dy;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        float t = (float)(dy + sz) / (float)(2 * sz);
        int32_t half = (int32_t)(t * sz * 0.96f);
        for (int32_t dx = -half; dx <= half; dx++) {
            int32_t gx = cx + dx;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            int edge = (dx <= -half + 2 || dx >= half - 2 || dy >= sz - 2);
            if (edge) prism_blend_pixel(dst, 255, 244, 154, 255);
            else if (t > 0.42f && dx > -half / 2 && dx < half / 2) prism_blend_pixel(dst, 255, 165, 198, 225);
            else prism_blend_pixel(dst, 255, 228, 108, 76);
        }
    }
}

#endif /* PRISM_GLASS_H */
