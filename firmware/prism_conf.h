#ifndef PRISM_CONF_H
#define PRISM_CONF_H

#include <stdint.h>
#include "prism_state.h"

#define PRISM_MAX_CUSTOM_ENTRIES 12
#define PRISM_THEME_AURORA    0
#define PRISM_THEME_CUPERTINO 1
#define PRISM_THEME_GLYPH     2
#define PRISM_THEME_CHOMP     3
#define PRISM_THEME_NEBULA    4
#define PRISM_THEME_COUNT     5

typedef struct {
    char label[49];
    char loader[64];
    char icon[24];
    char partuuid[37];
    uint8_t hidden;
} PrismCustomEntry;

typedef struct {
    int16_t timeout;
    char default_entry[49];
    uint8_t high_contrast;
    uint8_t reduced_motion;
    uint8_t text_mode;
    uint8_t show_hidden;
    uint8_t auto_detect;
    uint8_t theme;
    uint8_t entry_count;
    PrismCustomEntry entries[PRISM_MAX_CUSTOM_ENTRIES];
} PrismConf;

static inline void prism_conf_defaults(PrismConf *cfg) {
    uint8_t *p = (uint8_t *)cfg;
    for (uint32_t i = 0; i < sizeof(*cfg); i++) p[i] = 0;
    cfg->timeout = -1;
    cfg->auto_detect = 1;
}

static inline int prism_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static inline int prism_ci_eq(const char *a, const char *b) {
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return 0;
        a++;
        b++;
    }
    return *a == *b;
}

static inline void prism_copy_trim(char *dst, uint32_t dst_sz, const char *src, uint32_t len) {
    while (len > 0 && prism_is_space(*src)) { src++; len--; }
    while (len > 0 && prism_is_space(src[len - 1])) len--;
    if (len >= dst_sz) len = dst_sz - 1;
    for (uint32_t i = 0; i < len; i++) dst[i] = src[i];
    dst[len] = '\0';
}

static inline int prism_parse_bool(const char *val) {
    return prism_ci_eq(val, "1") || prism_ci_eq(val, "true") ||
           prism_ci_eq(val, "yes") || prism_ci_eq(val, "on");
}

static inline int prism_parse_int(const char *val, int *out) {
    int sign = 1, n = 0, any = 0;
    if (*val == '-') { sign = -1; val++; }
    while (*val >= '0' && *val <= '9') {
        n = n * 10 + (*val - '0');
        val++;
        any = 1;
        if (n > 10000) return 0;
    }
    if (!any || *val != '\0') return 0;
    *out = sign * n;
    return 1;
}

static inline void prism_conf_parse(const char *text, uint32_t text_len, PrismConf *cfg) {
    prism_conf_defaults(cfg);
    int in_entry = 0;
    PrismCustomEntry cur;
    for (uint32_t i = 0; i < sizeof(cur); i++) ((uint8_t *)&cur)[i] = 0;

    uint32_t pos = 0;
    while (pos < text_len) {
        uint32_t line_start = pos;
        while (pos < text_len && text[pos] != '\n') pos++;
        uint32_t line_end = pos;
        if (pos < text_len) pos++;

        /* Strip inline comment */
        uint32_t eff_end = line_start;
        while (eff_end < line_end && text[eff_end] != '#') eff_end++;

        char line[160];
        prism_copy_trim(line, sizeof(line), text + line_start, eff_end - line_start);
        if (line[0] == '\0') continue;

        if (prism_ci_eq(line, "[entry]")) {
            if (in_entry && cur.label[0] && prism_validate_loader_path(cur.loader, 64) &&
                cfg->entry_count < PRISM_MAX_CUSTOM_ENTRIES) {
                cfg->entries[cfg->entry_count++] = cur;
            }
            for (uint32_t i = 0; i < sizeof(cur); i++) ((uint8_t *)&cur)[i] = 0;
            cur.icon[0] = 'l'; cur.icon[1] = 'i'; cur.icon[2] = 'n';
            cur.icon[3] = 'u'; cur.icon[4] = 'x'; cur.icon[5] = '\0';
            in_entry = 1;
            continue;
        }

        uint32_t eq = 0;
        while (line[eq] && line[eq] != '=') eq++;
        if (line[eq] != '=') continue;

        char key[32], val[96];
        prism_copy_trim(key, sizeof(key), line, eq);
        uint32_t vlen = 0;
        while (line[eq + 1 + vlen]) vlen++;
        prism_copy_trim(val, sizeof(val), line + eq + 1, vlen);

        if (in_entry) {
            if (prism_ci_eq(key, "label")) prism_copy_trim(cur.label, sizeof(cur.label), val, (uint32_t)sizeof(val));
            else if (prism_ci_eq(key, "loader")) {
                char tmp[64];
                uint32_t t = 0;
                while (val[t] && t < 63) { tmp[t] = (val[t] == '/') ? '\\' : val[t]; t++; }
                tmp[t] = '\0';
                if (prism_validate_loader_path(tmp, 64)) {
                    prism_copy_trim(cur.loader, sizeof(cur.loader), tmp, t);
                }
            } else if (prism_ci_eq(key, "icon")) {
                uint32_t il = 0;
                while (val[il]) il++;
                prism_copy_trim(cur.icon, sizeof(cur.icon), val, il);
            } else if (prism_ci_eq(key, "partuuid")) {
                uint32_t pl = 0;
                while (val[pl]) pl++;
                prism_copy_trim(cur.partuuid, sizeof(cur.partuuid), val, pl);
            } else if (prism_ci_eq(key, "hidden")) {
                cur.hidden = (uint8_t)prism_parse_bool(val);
            }
        } else {
            if (prism_ci_eq(key, "timeout")) {
                int n = -1;
                if (prism_parse_int(val, &n) && n >= -1 && n <= 300) cfg->timeout = (int16_t)n;
            } else if (prism_ci_eq(key, "default")) {
                uint32_t dl = 0;
                while (val[dl]) dl++;
                prism_copy_trim(cfg->default_entry, sizeof(cfg->default_entry), val, dl);
            } else if (prism_ci_eq(key, "high_contrast")) {
                cfg->high_contrast = (uint8_t)prism_parse_bool(val);
            } else if (prism_ci_eq(key, "reduced_motion")) {
                cfg->reduced_motion = (uint8_t)prism_parse_bool(val);
            } else if (prism_ci_eq(key, "text_mode")) {
                cfg->text_mode = (uint8_t)prism_parse_bool(val);
            } else if (prism_ci_eq(key, "show_hidden")) {
                cfg->show_hidden = (uint8_t)prism_parse_bool(val);
            } else if (prism_ci_eq(key, "auto_detect")) {
                cfg->auto_detect = (uint8_t)prism_parse_bool(val);
            } else if (prism_ci_eq(key, "theme")) {
                if (prism_ci_eq(val, "cupertino") || prism_ci_eq(val, "macos")) cfg->theme = PRISM_THEME_CUPERTINO;
                else if (prism_ci_eq(val, "glyph-matrix") || prism_ci_eq(val, "glyph") || prism_ci_eq(val, "nothing")) cfg->theme = PRISM_THEME_GLYPH;
                else if (prism_ci_eq(val, "chomp-arcade") || prism_ci_eq(val, "chomp") || prism_ci_eq(val, "pacman")) cfg->theme = PRISM_THEME_CHOMP;
                else if (prism_ci_eq(val, "nebula-warp") || prism_ci_eq(val, "nebula") || prism_ci_eq(val, "space")) cfg->theme = PRISM_THEME_NEBULA;
                else cfg->theme = PRISM_THEME_AURORA;
            }
        }
    }
    if (in_entry && cur.label[0] && prism_validate_loader_path(cur.loader, 64) &&
        cfg->entry_count < PRISM_MAX_CUSTOM_ENTRIES) {
        cfg->entries[cfg->entry_count++] = cur;
    }
}

#endif /* PRISM_CONF_H */
