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
/*
 * Ultra-lightweight Chomp Arcade (Pac-Man-inspired retro maze) & Nebula 3D Warp sprites.
 * Zero heap allocation, pure integer math — runs smoothly at 60 FPS inside UEFI!
 */
static inline void prism_draw_chomp_sprite(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t cx, int32_t cy, int32_t rad, int mouth_open, int dir_right
) {
    /* Yellow #FFD400 munching hero with animated triangular wedge mouth + crisp eye */
    for (int32_t dy = -rad; dy <= rad; dy++) {
        int32_t gy = cy + dy; if (gy < 0 || gy >= (int32_t)fh) continue;
        for (int32_t dx = -rad; dx <= rad; dx++) {
            int32_t gx = cx + dx; if (gx < 0 || gx >= (int32_t)fw) continue;
            if (dx * dx + dy * dy > rad * rad) continue;
            int32_t mx = dir_right ? dx : -dx;
            int32_t ady = dy < 0 ? -dy : dy;
            /* Animated mouth wedge (0 = closed, 1 = medium, 2 = wide open) */
            if (mouth_open > 0 && mx > 0 && ady * 10 < mx * (mouth_open == 2 ? 9 : 4)) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            /* Crisp eye dot */
            int32_t ex = dir_right ? rad / 5 : -rad / 5;
            if ((dx - ex) * (dx - ex) + (dy + rad / 2) * (dy + rad / 2) <= (rad / 6 + 1) * (rad / 6 + 1)) {
                dst[0] = 16; dst[1] = 12; dst[2] = 12; dst[3] = 255;
            } else {
                dst[0] = 0; dst[1] = 216; dst[2] = 255; dst[3] = 255;
            }
        }
    }
}

static inline void prism_draw_ghost_sprite(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t cx, int32_t cy, int32_t rad,
    uint8_t gr, uint8_t gg, uint8_t gb, int phase
) {
    for (int32_t dy = -rad; dy <= rad; dy++) {
        int32_t gy = cy + dy; if (gy < 0 || gy >= (int32_t)fh) continue;
        for (int32_t dx = -rad; dx <= rad; dx++) {
            int32_t gx = cx + dx; if (gx < 0 || gx >= (int32_t)fw) continue;
            if (dy < 0 && dx * dx + dy * dy > rad * rad) continue;
            /* Animated wavy bottom skirt */
            if (dy > rad * 6 / 10) {
                int wave = (((dx + rad + phase) / 4) & 1);
                if (wave == 0 && dy > rad * 75 / 100) continue;
            }
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            dst[0] = gb; dst[1] = gg; dst[2] = gr; dst[3] = 255;
        }
    }
    /* Expressive white eyes + blue pupils looking forward */
    int32_t e_off = rad * 38 / 100, er = rad / 4 + 1;
    for (int side = -1; side <= 1; side += 2) {
        int32_t ecx = cx + side * e_off, ecy = cy - rad / 6;
        for (int32_t dy = -er; dy <= er; dy++) {
            int32_t gy = ecy + dy; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t dx = -er; dx <= er; dx++) {
                int32_t gx = ecx + dx; if (gx < 0 || gx >= (int32_t)fw) continue;
                if (dx * dx + dy * dy > er * er) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                int pupil = ((dx - 1) * (dx - 1) + dy * dy <= (er / 2) * (er / 2));
                if (pupil) { dst[0] = 220; dst[1] = 60; dst[2] = 20; dst[3] = 255; }
                else { dst[0] = 255; dst[1] = 255; dst[2] = 255; dst[3] = 255; }
            }
        }
    }
}

/* Draw the live animated Chomp Arcade track (pellets + munching hero + 2 ghosts!) */
static inline void prism_draw_chomp_track(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t y_center, int32_t phase /* 0..1000 */
) {
    int32_t band_h = 34;
    int32_t y0 = y_center - band_h / 2;
    /* Clear strip cleanly with cobalt arcade walls */
    for (int32_t dy = 0; dy < band_h; dy++) {
        int32_t gy = y0 + dy; if (gy < 0 || gy >= (int32_t)fh) continue;
        int is_wall = (dy == 0 || dy == 1 || dy == band_h - 2 || dy == band_h - 1);
        for (uint32_t px = 0; px < fw; px++) {
            uint8_t *dst = fb + ((uint32_t)gy * fw + px) * 4;
            if (is_wall) { dst[0] = 255; dst[1] = 92; dst[2] = 36; dst[3] = 255; } /* Electric arcade blue */
            else { dst[0] = 14; dst[1] = 6; dst[2] = 5; dst[3] = 255; }
        }
    }
    int32_t hero_x = (int32_t)((phase * (int32_t)(fw + 200)) / 1000) - 100;
    /* Glowing golden pellets ahead of Chomp (already eaten behind him!) */
    for (int32_t px = 28; px < (int32_t)fw - 20; px += 34) {
        if (px <= hero_x + 4) continue;
        int big = ((px / 34) % 8 == 3);
        int32_t pr = big ? 5 : 2;
        for (int32_t dy = -pr; dy <= pr; dy++) {
            int32_t gy = y_center + dy; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t dx = -pr; dx <= pr; dx++) {
                int32_t gx = px + dx; if (gx < 0 || gx >= (int32_t)fw) continue;
                if (dx * dx + dy * dy <= pr * pr) {
                    uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                    dst[0] = big ? 175 : 140; dst[1] = big ? 218 : 196; dst[2] = 255; dst[3] = 255;
                }
            }
        }
    }
    /* Chasing Ghost 1 (Blinky Red) & Ghost 2 (Inky Cyan) */
    int32_t g1x = hero_x - 62, g2x = hero_x - 106;
    if (g1x > -24 && g1x < (int32_t)fw + 24) prism_draw_ghost_sprite(fb, fw, fh, g1x, y_center, 11, 255, 58, 58, phase / 18);
    if (g2x > -24 && g2x < (int32_t)fw + 24) prism_draw_ghost_sprite(fb, fw, fh, g2x, y_center, 11, 64, 224, 255, phase / 18 + 2);
    /* Munching yellow hero */
    int mouth = ((phase / 24) % 3); /* 0=closed, 1=mid, 2=wide */
    if (hero_x > -24 && hero_x < (int32_t)fw + 24) prism_draw_chomp_sprite(fb, fw, fh, hero_x, y_center, 12, mouth, 1);
}

/* Draw live 3D perspective warp star strip (zero trig, pure integer math, 60 FPS!) */
static inline void prism_draw_3d_warp_strip(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    int32_t y0, int32_t h, int32_t phase, uint8_t cr, uint8_t cg, uint8_t cb
) {
    for (int32_t dy = 0; dy < h; dy++) {
        int32_t gy = y0 + dy; if (gy < 0 || gy >= (int32_t)fh) continue;
        for (uint32_t px = 0; px < fw; px++) {
            uint8_t *dst = fb + ((uint32_t)gy * fw + px) * 4;
            dst[0] = (uint8_t)(cb / 10); dst[1] = (uint8_t)(cg / 12); dst[2] = (uint8_t)(cr / 14); dst[3] = 255;
        }
    }
    for (int s = 0; s < 36; s++) {
        uint32_t seed = (uint32_t)(s * 2654435761u);
        int32_t speed = 1 + (int32_t)(seed % 3);
        int32_t x = (int32_t)(((seed >> 8) + (uint32_t)(phase * speed * (int32_t)fw / 1000)) % fw);
        int32_t y = y0 + (int32_t)((seed >> 16) % (uint32_t)(h > 0 ? h : 1));
        int32_t len = 3 + speed * 4;
        for (int32_t k = 0; k < len; k++) {
            int32_t gx = x - k;
            if (gx < 0 || gx >= (int32_t)fw || y < 0 || y >= (int32_t)fh) continue;
            uint8_t *dst = fb + ((uint32_t)y * fw + (uint32_t)gx) * 4;
            uint8_t br = (uint8_t)((len - k) * 255 / len);
            dst[0] = (uint8_t)((cb * br) / 255); dst[1] = (uint8_t)((cg * br) / 255); dst[2] = (uint8_t)((cr * br) / 255); dst[3] = 255;
        }
    }
}

static inline void prism_render_chomp_backdrop(uint8_t *out, uint32_t fw, uint32_t fh) {
    for (uint32_t y = 0; y < fh; y++) {
        int scan = (y & 3) == 3;
        for (uint32_t x = 0; x < fw; x++) {
            uint8_t *dst = out + (y * fw + x) * 4;
            uint8_t r = scan ? 3 : 6, g = scan ? 3 : 7, b = scan ? 10 : 20;
            /* Faint cobalt arcade grid maze background */
            if (((x % 72) == 0 || (y % 72) == 0) && !scan) { r = 10; g = 24; b = 68; }
            dst[0] = b; dst[1] = g; dst[2] = r; dst[3] = 255;
        }
    }
    /* Crisp neon-blue arcade outer maze double-walls */
    for (uint32_t x = 10; x < fw - 10; x++) {
        for (int dy = 0; dy < 2; dy++) {
            uint8_t *t = out + ((uint32_t)(10 + dy) * fw + x) * 4;
            uint8_t *bt = out + ((fh - 12 + (uint32_t)dy) * fw + x) * 4;
            t[0] = 255; t[1] = 102; t[2] = 32; t[3] = 255;
            bt[0] = 255; bt[1] = 102; bt[2] = 32; bt[3] = 255;
        }
    }
}

static inline void prism_render_nebula_backdrop(uint8_t *out, uint32_t fw, uint32_t fh) {
    /* Deep 3D space perspective starfield + glowing cyan/magenta nebula horizon */
    int32_t cx = (int32_t)(fw / 2), cy = (int32_t)(fh / 2);
    for (uint32_t y = 0; y < fh; y++) {
        int32_t dy = (int32_t)y - cy;
        int32_t ady = dy < 0 ? -dy : dy;
        for (uint32_t x = 0; x < fw; x++) {
            int32_t dx = (int32_t)x - cx;
            int32_t adx = dx < 0 ? -dx : dx;
            int32_t dist2 = (dx * dx) / 2 + dy * dy;
            int32_t r = 4, g = 6, b = 18;
            /* Smooth seamless cyan -> indigo -> magenta radial warp nebula (zero center seam!) */
            int32_t maxd = (int32_t)(fh * fh / 2);
            if (dist2 < maxd) {
                int32_t t = (maxd - dist2) * 255 / maxd;
                int32_t lr = ((dx + cx) * 255) / (int32_t)(fw > 0 ? fw : 1);
                if (lr < 0) lr = 0;
                if (lr > 255) lr = 255;
                int32_t nr = (12 * (255 - lr) + 74 * lr) / 255;
                int32_t ng = (68 * (255 - lr) + 20 * lr) / 255;
                int32_t nb = (108 * (255 - lr) + 102 * lr) / 255;
                r += (t * nr) / 255;
                g += (t * ng) / 255;
                b += (t * nb) / 255;
            }
            /* Subtle 3D radial perspective warp rays */
            if (ady > 24 || adx > 24) {
                int32_t slope = (adx * 16) / (ady > 0 ? ady : 1);
                if (dy > 40 && (slope == 4 || slope == 10 || slope == 20 || slope == 36)) {
                    r += 8; g += 26; b += 42;
                }
            }
            /* Crisp starfield dots */
            uint32_t h = (x * 73856093u) ^ (y * 19349663u);
            if ((h % 1409u) == 0) { r = 210; g = 240; b = 255; }
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            uint8_t *dst = out + (y * fw + x) * 4;
            dst[0] = (uint8_t)b; dst[1] = (uint8_t)g; dst[2] = (uint8_t)r; dst[3] = 255;
        }
    }
}

/* Draw holographic corner reticle brackets for Nebula 3D Warp & Chomp Arcade */
static inline void prism_draw_liquid_card_themed(
    uint8_t *fb, const uint8_t *bg_cache, uint32_t fw, uint32_t fh,
    int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
    uint8_t accent_r, uint8_t accent_g, uint8_t accent_b,
    int selected, int high_contrast, int unavailable,
    int32_t sheen_phase,
    int theme_id /* 0=Aurora, 1=Cupertino Pro, 2=Glyph 8-Bit, 3=Chomp Arcade, 4=Nebula 3D Warp */
) {
    if (theme_id == 3 && !high_contrast) {
        /* Chomp Arcade (Pac-Man-inspired): electric cobalt double maze border, glowing golden selected rim! */
        for (int32_t py = 0; py < h; py++) {
            int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = 0; px < w; px++) {
                int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                uint8_t mask = prism_rounded_mask(px, py, w, h, 18);
                if (mask == 0) continue;
                int32_t dx = 0, dy = 0;
                if (px < 18) dx = 18 - px;
                else if (px >= w - 18) dx = px - (w - 19);
                if (py < 18) dy = 18 - py;
                else if (py >= h - 18) dy = py - (h - 19);
                int d2 = dx * dx + dy * dy;
                int bw = selected ? 4 : 2;
                int is_outer = (px < bw || px >= w - bw || py < bw || py >= h - bw || (dx > 0 && dy > 0 && d2 >= (18 - bw) * (18 - bw)));
                int is_inner = (selected && (px == 9 || px == w - 10 || py == 9 || py == h - 10));
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                if (is_outer) {
                    if (selected) { dst[0] = 0; dst[1] = 216; dst[2] = 255; dst[3] = 255; } /* Chomp Gold */
                    else { dst[0] = 255; dst[1] = 104; dst[2] = 32; dst[3] = 255; } /* Neon Maze Blue */
                } else if (is_inner) {
                    dst[0] = 255; dst[1] = 120; dst[2] = 40; dst[3] = 255;
                } else {
                    uint8_t base = selected ? 20 : 12;
                    dst[0] = (uint8_t)(base + 22); dst[1] = (uint8_t)(base + 4); dst[2] = base; dst[3] = 242;
                }
            }
        }
        return;
    }

    if (theme_id == 4 && !high_contrast) {
        /* Nebula 3D Warp: translucent dark holographic HUD panel with glowing cyan corner reticles! */
        for (int32_t py = 0; py < h; py++) {
            int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = 0; px < w; px++) {
                int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                uint8_t mask = prism_rounded_mask(px, py, w, h, 14);
                if (mask == 0) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                int in_corner = ((px < 26 || px >= w - 26) && (py < 26 || py >= h - 26));
                int border = (px < 2 || px >= w - 2 || py < 2 || py >= h - 2);
                int thick_c = in_corner && (px < 4 || px >= w - 4 || py < 4 || py >= h - 4);
                if (thick_c && selected) { dst[0] = 255; dst[1] = 236; dst[2] = 72; dst[3] = 255; }
                else if (border) {
                    if (selected) prism_blend_pixel(dst, 255, 224, 56, 255);
                    else prism_blend_pixel(dst, 195, 130, 80, 180);
                } else {
                    const uint8_t *bg = bg_cache + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                    uint8_t fr = (uint8_t)((bg[2] * 90 + (selected ? 16 : 8) * 165) / 255);
                    uint8_t fg = (uint8_t)((bg[1] * 90 + (selected ? 38 : 18) * 165) / 255);
                    uint8_t fb2 = (uint8_t)((bg[0] * 90 + (selected ? 76 : 42) * 165) / 255);
                    if ((py & 3) == 0) { fr += 4; fg += 6; fb2 += 8; } /* subtle holo scanline */
                    prism_blend_pixel(dst, fb2, fg, fr, (uint8_t)((220 * mask) / 255));
                }
            }
        }
        return;
    }
    if (theme_id == 2 && !high_contrast) {
        /* Glyph Matrix (8-bit retro video-game x Nothing OS): chunky stepped corners, block shadow & Signal Red LED frame */
        int32_t sh = selected ? 10 : 6;
        for (int32_t py = sh; py < h + sh; py++) {
            int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = sh; px < w + sh; px++) {
                int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                int32_t lx = px - sh, ly = py - sh;
                if ((lx < 8 && ly < 8) || (lx >= w - 8 && ly < 8) || (lx < 8 && ly >= h - 8) || (lx >= w - 8 && ly >= h - 8)) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                dst[0] = selected ? 26 : 4; dst[1] = selected ? 14 : 4; dst[2] = selected ? 92 : 4; dst[3] = 255;
            }
        }
        for (int32_t py = 0; py < h; py++) {
            int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = 0; px < w; px++) {
                int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                /* Pixel-stepped 8-bit chamfered corners */
                if ((px < 8 && py < 8) || (px >= w - 8 && py < 8) || (px < 8 && py >= h - 8) || (px >= w - 8 && py >= h - 8)) continue;
                int bw = selected ? 4 : 3;
                int is_outer = (px < bw || px >= w - bw || py < bw || py >= h - bw ||
                                (px < 12 && py < 12) || (px >= w - 12 && py < 12) ||
                                (px < 12 && py >= h - 12) || (px >= w - 12 && py >= h - 12));
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                if (is_outer) {
                    if (selected) { dst[0] = 42; dst[1] = 42; dst[2] = 255; dst[3] = 255; } /* Signal Red #FF2A2A */
                    else { dst[0] = 98; dst[1] = 94; dst[2] = 94; dst[3] = 255; }
                } else {
                    uint8_t base = selected ? 28 : 18;
                    if (((px / 4) % 3 == 0) && ((py / 4) % 3 == 0)) base += 6; /* pixel matrix texture */
                    if ((py % 4) == 3) base -= 3; /* retro scanline */
                    dst[0] = (uint8_t)(base + 3); dst[1] = base; dst[2] = base; dst[3] = 255;
                }
            }
        }
        if (selected && !unavailable) {
            /* Chunky 8-bit glowing Signal-Red indicator square top-left (3x3 pixel block) */
            for (int32_t py = 18; py < 30; py++) {
                int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
                for (int32_t px = 18; px < 30; px++) {
                    int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                    uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                    dst[0] = 42; dst[1] = 42; dst[2] = 255; dst[3] = 255;
                }
            }
        }
        return;
    }

    if (theme_id == 1 && !high_contrast) {
        /* Cupertino Pro (macOS Sequoia Dark Studio): smoked translucent glass + whisper shadow + crystalline 1px rim */
        int32_t pad_x = 30, pad_t = 24, pad_b = 38;
        int32_t sh_off_y = selected ? 18 : 11;
        for (int32_t py = -pad_t; py < h + pad_b; py++) {
            int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = -pad_x; px < w + pad_x; px++) {
                int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                int32_t ix = (px < radius) ? radius : ((px >= w - radius) ? (w - radius - 1) : px);
                int32_t iy = (py < radius) ? radius : ((py >= h - radius) ? (h - radius - 1) : py);
                int32_t ex = px - ix, ey = py - iy;
                if (ex * ex + ey * ey <= radius * radius) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                /* Soft ambient white halo on selected card */
                if (selected) {
                    int32_t ed2 = ex * ex + ey * ey;
                    int32_t outer = radius + 22;
                    if (ed2 < outer * outer) {
                        int32_t norm = (outer * outer - ed2) * 255 / (outer * outer - radius * radius);
                        uint8_t ga = (uint8_t)((norm * norm * 38) / (255 * 255));
                        if (ga > 0) prism_blend_pixel(dst, 255, 244, 224, ga);
                    }
                }
                int32_t sy = py - sh_off_y;
                int32_t siy = (sy < radius) ? radius : ((sy >= h - radius) ? (h - radius - 1) : sy);
                int32_t sdist2 = ex * ex + (sy - siy) * (sy - siy);
                int32_t s_outer = radius + 28;
                if (sdist2 < s_outer * s_outer) {
                    int32_t norm = (s_outer * s_outer - sdist2) * 255 / (s_outer * s_outer);
                    uint8_t sa = (uint8_t)((norm * norm * (selected ? 148 : 96)) / (255 * 255));
                    if (sa > 0) prism_blend_pixel(dst, 14, 8, 6, sa);
                }
            }
        }
        for (int32_t py = 0; py < h; py++) {
            int32_t gy = y + py; if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = 0; px < w; px++) {
                int32_t gx = x + px; if (gx < 0 || gx >= (int32_t)fw) continue;
                uint8_t mask = prism_rounded_mask(px, py, w, h, radius);
                if (mask == 0) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                int32_t sx0 = gx - 16; if (sx0 < 0) sx0 = 0;
                int32_t sx1 = gx + 16; if (sx1 >= (int32_t)fw) sx1 = (int32_t)fw - 1;
                int32_t sy0 = gy - 16; if (sy0 < 0) sy0 = 0;
                int32_t sy1 = gy + 16; if (sy1 >= (int32_t)fh) sy1 = (int32_t)fh - 1;
                const uint8_t *p0 = bg_cache + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                const uint8_t *p1 = bg_cache + ((uint32_t)sy0 * fw + (uint32_t)sx0) * 4;
                const uint8_t *p2 = bg_cache + ((uint32_t)sy0 * fw + (uint32_t)sx1) * 4;
                const uint8_t *p3 = bg_cache + ((uint32_t)sy1 * fw + (uint32_t)sx0) * 4;
                const uint8_t *p4 = bg_cache + ((uint32_t)sy1 * fw + (uint32_t)sx1) * 4;
                uint32_t rb = (p0[0]*2 + p1[0] + p2[0] + p3[0] + p4[0]) / 6u;
                uint32_t rg = (p0[1]*2 + p1[1] + p2[1] + p3[1] + p4[1]) / 6u;
                uint32_t rr = (p0[2]*2 + p1[2] + p2[2] + p3[2] + p4[2]) / 6u;
                /* Smoked dark obsidian-pearl frosted glass (ultra-premium macOS Dark Mode!) */
                uint32_t smoke = selected ? 105u : 138u;
                uint32_t mr = (rr * (255u - smoke) + 28u * smoke) / 255u;
                uint32_t mg = (rg * (255u - smoke) + 32u * smoke) / 255u;
                uint32_t mb = (rb * (255u - smoke) + 46u * smoke) / 255u;
                /* Subtle luminous sheen across top 38% */
                if (py < h * 38 / 100) {
                    uint32_t gl = (uint32_t)(((h * 38 / 100) - py) * (selected ? 38 : 20) / (h * 38 / 100));
                    mr += gl; mg += gl; mb += gl + 4;
                }
                if (mr > 255) mr = 255;
                if (mg > 255) mg = 255;
                if (mb > 255) mb = 255;
                /* Crystalline hairline 1px/2px top-lit Apple specular rim */
                int32_t dx = 0, dy = 0;
                if (px < radius) dx = radius - px;
                else if (px >= w - radius) dx = px - (w - radius - 1);
                if (py < radius) dy = radius - py;
                else if (py >= h - radius) dy = py - (h - radius - 1);
                int bw = selected ? 2 : 1;
                int border = (px < bw || px >= w - bw || py < bw || py >= h - bw ||
                              (dx > 0 && dy > 0 && dx * dx + dy * dy >= (radius - bw) * (radius - bw)));
                if (border) {
                    uint32_t rim = selected ? 242u : (uint32_t)(180 - (py * 80 / h));
                    mr = (mr * 60u + rim * 195u) / 255u;
                    mg = (mg * 60u + rim * 198u) / 255u;
                    mb = (mb * 60u + 255u * 195u) / 255u;
                }
                prism_blend_pixel(dst, (uint8_t)mb, (uint8_t)mg, (uint8_t)mr, mask);
            }
        }
        return;
    }

    /* Default: Aurora Glass (theme 0) or High Contrast */
    int32_t pad_chk = high_contrast ? 1 : 0; (void)pad_chk;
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

static inline void prism_draw_liquid_card(
    uint8_t *fb, const uint8_t *bg_cache, uint32_t fw, uint32_t fh,
    int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
    uint8_t accent_r, uint8_t accent_g, uint8_t accent_b,
    int selected, int high_contrast, int unavailable,
    int32_t sheen_phase
) {
    prism_draw_liquid_card_themed(fb, bg_cache, fw, fh, x, y, w, h, radius,
                                  accent_r, accent_g, accent_b, selected,
                                  high_contrast, unavailable, sheen_phase, 0);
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

/* Render Cupertino Pro (macOS Sequoia Dark Studio) backdrop with silky atmospheric orbs & dither. */
static inline void prism_render_cupertino_backdrop(uint8_t *out, uint32_t fw, uint32_t fh) {
    for (uint32_t y = 0; y < fh; y++) {
        uint32_t ty = (y * 1000u) / (fh > 1 ? fh - 1 : 1);
        for (uint32_t x = 0; x < fw; x++) {
            uint32_t tx = (x * 1000u) / (fw > 1 ? fw - 1 : 1);
            /* Deep midnight slate -> ocean teal -> warm amber/plum studio horizon */
            int32_t r = 10 + (int32_t)(tx * 22 / 1000) + (int32_t)(ty * 26 / 1000);
            int32_t g = 16 + (int32_t)((1000 - ty) * 28 / 1000) + (int32_t)(tx * 12 / 1000);
            int32_t b = 34 + (int32_t)((1000 - tx) * 32 / 1000) + (int32_t)(ty * 14 / 1000);

            /* Flowing silky macOS-style horizon wave band */
            int32_t wave_y = (int32_t)(fh * 58 / 100) + (int32_t)((((int32_t)tx - 500) * ((int32_t)tx - 500)) / 2400) - (int32_t)(tx / 12);
            int32_t wd = (int32_t)y - wave_y; if (wd < 0) wd = -wd;
            if (wd < (int32_t)(fh / 4)) {
                int32_t wt = ((int32_t)(fh / 4) - wd) * 255 / (int32_t)(fh / 4);
                int32_t w2 = (wt * wt) / 255;
                /* Warm copper/gold on right, serene cyan/indigo on left */
                r += (int32_t)(w2 * (14 + tx * 88 / 1000) / 255);
                g += (int32_t)(w2 * (46 + (1000 - tx) * 30 / 1000) / 255);
                b += (int32_t)(w2 * (92 + (1000 - tx) * 44 / 1000) / 255);
            }
            /* Subtle ambient studio light orb upper-left */
            int32_t dx1 = (int32_t)x - (int32_t)(fw / 5), dy1 = (int32_t)y - (int32_t)(fh / 6);
            int32_t d1 = (dx1 * dx1 + dy1 * dy1) / (int32_t)((fw * fw) / 14 + 1);
            if (d1 < 64) { int32_t w = 64 - d1; r += w / 2; g += w; b += w + 28; }
            /* Subtle plum-rose glow bottom-right */
            int32_t dx2 = (int32_t)x - (int32_t)(fw * 4 / 5), dy2 = (int32_t)y - (int32_t)(fh * 5 / 6);
            int32_t d2 = (dx2 * dx2 + dy2 * dy2) / (int32_t)((fw * fw) / 11 + 1);
            if (d2 < 68) { int32_t w = 68 - d2; r += w + 24; g += w / 3; b += w + 12; }
            /* Fine anti-banding micro-dither */
            int32_t dither = (int32_t)(((x * 17u + y * 31u) & 3u)) - 1;
            r += dither; g += dither; b += dither;
            if (r < 0) r = 0;
            if (g < 0) g = 0;
            if (b < 0) b = 0;
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            uint8_t *dst = out + (y * fw + x) * 4;
            dst[0] = (uint8_t)b; dst[1] = (uint8_t)g; dst[2] = (uint8_t)r; dst[3] = 255;
        }
    }
}

static inline void prism_render_glyph_backdrop(uint8_t *out, uint32_t fw, uint32_t fh) {
    /* 8-bit retro-arcade x Nothing OS dot-matrix obsidian (#08080A) backdrop */
    for (uint32_t y = 0; y < fh; y++) {
        uint32_t by = y / 4; /* 4x4 crisp pixel blocks! */
        for (uint32_t x = 0; x < fw; x++) {
            uint32_t bx = x / 4;
            uint8_t *dst = out + (y * fw + x) * 4;
            uint8_t r = 10, g = 10, b = 13;
            /* Alternating faint CRT scanline feel */
            if ((y & 3) == 3) { r = 6; g = 6; b = 8; }
            /* Chunky 8-bit dot-matrix grid */
            if ((bx % 6) == 0 && (by % 6) == 0) { r = 42; g = 42; b = 48; }
            /* Retro pixel '+' crosshairs at major intersections */
            int mx = (int)(bx % 24), my = (int)(by % 24);
            if ((mx == 0 && (my == 1 || my == 23)) || (my == 0 && (mx == 1 || mx == 23))) {
                r = 68; g = 68; b = 76;
            }
            /* Subtle pseudo-random 8-bit stars in upper half */
            uint32_t h = (bx * 73856093u) ^ (by * 19349663u);
            if (y < fh * 2 / 3 && (h % 997u) == 0) {
                if ((h & 7u) == 0) { r = 255; g = 52; b = 52; } /* rare Signal Red pixel star */
                else { r = 165; g = 165; b = 178; }
            }
            dst[0] = b; dst[1] = g; dst[2] = r; dst[3] = 255;
        }
    }
    /* Crisp pixelated concentric retro radar rings behind hero */
    int32_t cx = (int32_t)(fw / 2) / 4, cy = (int32_t)(fh / 2) / 4;
    int32_t rr1 = (int32_t)(fh * 30 / 100) / 4;
    int32_t rr2 = (int32_t)(fh * 40 / 100) / 4;
    for (int32_t by = 0; by < (int32_t)(fh / 4); by++) {
        for (int32_t bx = 0; bx < (int32_t)(fw / 4); bx++) {
            int32_t dx = bx - cx, dy = by - cy;
            int32_t d2 = dx * dx + dy * dy;
            int on1 = (d2 >= (rr1 - 1) * (rr1 - 1) && d2 <= rr1 * rr1 && ((bx + by) & 1) == 0);
            int on2 = (d2 >= (rr2 - 1) * (rr2 - 1) && d2 <= rr2 * rr2 && ((bx ^ by) & 3) == 0);
            if (!on1 && !on2) continue;
            uint8_t r = on1 ? 190 : 72, g = on1 ? 36 : 72, b = on1 ? 36 : 82;
            for (int sy = 0; sy < 4 && (uint32_t)(by * 4 + sy) < fh; sy++) {
                for (int sx = 0; sx < 4 && (uint32_t)(bx * 4 + sx) < fw; sx++) {
                    uint8_t *dst = out + ((uint32_t)(by * 4 + sy) * fw + (uint32_t)(bx * 4 + sx)) * 4;
                    dst[0] = b; dst[1] = g; dst[2] = r; dst[3] = 255;
                }
            }
        }
    }
}

/* Draw chunky 8-bit LED-segmented Signal-Red scanner bar for Glyph Matrix theme. */
static inline void prism_draw_glyph_bar(uint8_t *fb, uint32_t fw, uint32_t fh, int32_t y0, int32_t h, int32_t phase) {
    if (fw == 0 || fh == 0 || h <= 0) return;
    int32_t cell = 14;
    int32_t cells = (int32_t)fw / cell;
    if (cells < 1) cells = 1;
    int32_t head = (phase * cells) / 1000;
    for (int32_t c = 0; c < cells; c++) {
        int32_t dist = c - head;
        if (dist < 0) dist = -dist;
        if (dist > cells / 2) dist = cells - dist;
        uint8_t r = 34, g = 34, b = 38;
        if (dist == 0) { r = 255; g = 54; b = 54; }
        else if (dist == 1) { r = 220; g = 38; b = 38; }
        else if (dist == 2) { r = 145; g = 28; b = 30; }
        else if (dist == 3) { r = 82; g = 22; b = 24; }
        int32_t x0 = c * cell + 2;
        int32_t x1 = c * cell + cell - 2;
        if (x1 > (int32_t)fw) x1 = (int32_t)fw;
        for (int32_t dy = 0; dy < h; dy++) {
            int32_t gy = y0 + dy;
            if (gy < 0 || gy >= (int32_t)fh) continue;
            for (int32_t px = x0; px < x1; px++) {
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)px) * 4;
                dst[0] = b; dst[1] = g; dst[2] = r; dst[3] = 255;
            }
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
