#ifndef PRISM_STATE_H
#define PRISM_STATE_H

#include <stdint.h>

#define PRISM_STATE_MAGIC "PRISMBT1"
#define PRISM_STATE_VERSION 1
#define PRISM_STATE_SIZE 128
#define PRISM_MAX_ATTEMPTS 10

#define PRISM_FLAG_ACTIVE          (1u << 0)
#define PRISM_FLAG_MANUAL_PIN      (1u << 1)
#define PRISM_FLAG_RECOVERY_PAUSED (1u << 2)
#define PRISM_FLAG_COMPLETE        (1u << 3)

#define PRISM_OS_NONE    0
#define PRISM_OS_LINUX   1
#define PRISM_OS_WINDOWS 2
#define PRISM_OS_OTHER   3

typedef struct __attribute__((packed)) {
    uint8_t  magic[8];
    uint16_t version;
    uint16_t flags;
    uint8_t  os_kind;
    uint8_t  attempts_left;
    uint8_t  attempts_done;
    uint8_t  reserved1;
    uint32_t generation;
    int16_t  timeout_sec;
    uint16_t reserved2;
    char     partuuid[36];
    char     loader_path[64];
    uint32_t crc32;
} PrismState;

_Static_assert(sizeof(PrismState) == PRISM_STATE_SIZE, "PrismState must be exactly 128 bytes");

static inline uint32_t prism_crc32(const uint8_t *data, uint32_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static inline int prism_str_eq_n(const char *a, const char *b, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        if (a[i] != b[i]) return 0;
    }
    return 1;
}

static inline int prism_validate_loader_path(const char *path, uint32_t max_len) {
    if (!path || max_len == 0 || path[0] != '\\') return 0;
    uint32_t len = 0;
    char prev = 0;
    while (len < max_len && path[len] != '\0') {
        unsigned char c = (unsigned char)path[len];
        if (c < 32 || c > 126 || c == '/') return 0;
        if (prev == '\\' && c == '.' && (len + 1 < max_len) &&
            (path[len + 1] == '\\' || path[len + 1] == '\0' ||
             (path[len + 1] == '.' && (len + 2 < max_len) &&
              (path[len + 2] == '\\' || path[len + 2] == '\0')))) {
            return 0;
        }
        prev = (char)c;
        len++;
    }
    if (len < 5 || len >= max_len) return 0;
    char e1 = path[len - 4], e2 = path[len - 3], e3 = path[len - 2], e4 = path[len - 1];
    if (e1 != '.') return 0;
    if ((e2 | 32) != 'e' || (e3 | 32) != 'f' || (e4 | 32) != 'i') return 0;
    return 1;
}

static inline int prism_state_validate(const PrismState *s) {
    if (!s) return 0;
    if (!prism_str_eq_n((const char *)s->magic, PRISM_STATE_MAGIC, 8)) return 0;
    if (s->version != PRISM_STATE_VERSION) return 0;
    uint32_t expected = prism_crc32((const uint8_t *)s, 124);
    if (expected != s->crc32) return 0;
    if (s->os_kind > PRISM_OS_OTHER) return 0;
    if (s->attempts_left > PRISM_MAX_ATTEMPTS) return 0;
    if (s->timeout_sec < -1 || s->timeout_sec > 300) return 0;
    if ((s->flags & PRISM_FLAG_ACTIVE) && !prism_validate_loader_path(s->loader_path, 64)) return 0;
    return 1;
}

static inline void prism_state_seal(PrismState *s) {
    for (int i = 0; i < 8; i++) s->magic[i] = (uint8_t)PRISM_STATE_MAGIC[i];
    s->version = PRISM_STATE_VERSION;
    s->reserved1 = 0;
    s->reserved2 = 0;
    s->crc32 = prism_crc32((const uint8_t *)s, 124);
}

static inline int prism_state_is_active(const PrismState *s) {
    return s && (s->flags & PRISM_FLAG_ACTIVE) && !(s->flags & PRISM_FLAG_RECOVERY_PAUSED);
}

/* Advances state for one boot attempt. Returns 1 if auto-handoff should run. */
static inline int prism_state_step(PrismState *s) {
    if (!prism_state_is_active(s)) return 0;
    if (s->attempts_left == 0) {
        s->flags = (uint16_t)((s->flags & ~PRISM_FLAG_ACTIVE) | PRISM_FLAG_RECOVERY_PAUSED);
        s->generation++;
        prism_state_seal(s);
        return 0;
    }
    s->attempts_left--;
    if (s->attempts_done < 255) s->attempts_done++;
    if (s->attempts_left == 0) {
        s->flags = (uint16_t)((s->flags & ~PRISM_FLAG_ACTIVE) | PRISM_FLAG_RECOVERY_PAUSED);
    }
    s->generation++;
    prism_state_seal(s);
    return 1;
}

#endif /* PRISM_STATE_H */
