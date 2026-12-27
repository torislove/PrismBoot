#include <efi.h>
#include <efilib.h>
#include <stdint.h>
#include "prism_state.h"
#include "prism_conf.h"
#include "prism_assets.h"
#include "prism_glass.h"

extern uint8_t _binary_art_pak_start[];

#define MAX_ENTRIES 20
#define CARDS_PER_PAGE 6
#define OS_IND_BOOT_TO_FW_UI 0x0000000000000001ULL

static EFI_GUID gEfiGlobalVarGuid = EFI_GLOBAL_VARIABLE;
static EFI_GUID gEfiSimpleFsGuid = SIMPLE_FILE_SYSTEM_PROTOCOL;

typedef struct __attribute__((packed)) {
    uint8_t  magic[4];
    uint16_t back_w;
    uint16_t back_h;
    uint16_t icon_sz;
    uint16_t entry_count;
    uint32_t back_len;
} PrismAssetHeader;

typedef struct __attribute__((packed)) {
    char     name[16];
    uint32_t offset;
    uint32_t length;
} PrismAssetEntry;

typedef enum {
    ENTRY_EFI_LOADER = 0,
    ENTRY_UEFI_SETUP = 1,
    ENTRY_REBOOT     = 2,
    ENTRY_POWEROFF   = 3,
} EntryKind;

typedef struct {
    char       label[49];
    char       icon[16];
    char       loader_ascii[64];
    CHAR16     loader_w[64];
    EFI_HANDLE fs_handle;
    uint8_t    os_kind;
    uint8_t    accent_r, accent_g, accent_b;
    EntryKind  kind;
    uint8_t    available;
} BootEntry;

typedef struct {
    const char *label;
    const char *icon;
    const char *loader;
    uint8_t     os_kind;
    uint8_t     r, g, b;
} KnownLoader;

static const KnownLoader kKnownLoaders[] = {
    {"Ubuntu",       "ubuntu",     "\\EFI\\ubuntu\\shimx64.efi",           PRISM_OS_LINUX,   242, 108,  46},
    {"Ubuntu",       "ubuntu",     "\\EFI\\ubuntu\\grubx64.efi",           PRISM_OS_LINUX,   242, 108,  46},
    {"Windows",      "windows",    "\\EFI\\Microsoft\\Boot\\bootmgfw.efi", PRISM_OS_WINDOWS,  58, 186, 255},
    {"Fedora",       "fedora",     "\\EFI\\fedora\\shimx64.efi",           PRISM_OS_LINUX,    84, 138, 255},
    {"Fedora",       "fedora",     "\\EFI\\fedora\\grubx64.efi",           PRISM_OS_LINUX,    84, 138, 255},
    {"Debian",       "debian",     "\\EFI\\debian\\shimx64.efi",           PRISM_OS_LINUX,   218,  66,  92},
    {"Arch Linux",   "arch",       "\\EFI\\arch\\grubx64.efi",             PRISM_OS_LINUX,    48, 182, 240},
    {"Linux Mint",   "linuxmint",  "\\EFI\\linuxmint\\shimx64.efi",        PRISM_OS_LINUX,   126, 214,  86},
    {"openSUSE",     "opensuse",   "\\EFI\\opensuse\\shimx64.efi",         PRISM_OS_LINUX,   116, 198,  52},
    {"Pop!_OS",      "pop",        "\\EFI\\Pop_OS\\shimx64.efi",           PRISM_OS_LINUX,    72, 198, 214},
    {"Manjaro",      "manjaro",    "\\EFI\\Manjaro\\grubx64.efi",          PRISM_OS_LINUX,    62, 206, 114},
    {"EndeavourOS",  "arch",       "\\EFI\\endeavouros\\grubx64.efi",      PRISM_OS_LINUX,   130, 120, 245},
    {"CachyOS",      "arch",       "\\EFI\\cachyos\\grubx64.efi",          PRISM_OS_LINUX,    42, 208, 198},
    {"Kali Linux",   "kali",       "\\EFI\\kali\\grubx64.efi",             PRISM_OS_LINUX,    56, 132, 245},
    {"elementary",   "elementary", "\\EFI\\elementary\\shimx64.efi",       PRISM_OS_LINUX,   100, 186, 255},
    {"Rocky Linux",  "rocky",      "\\EFI\\rocky\\shimx64.efi",            PRISM_OS_LINUX,    16, 185, 129},
    {"AlmaLinux",    "almalinux",  "\\EFI\\almalinux\\shimx64.efi",        PRISM_OS_LINUX,   255,  82,  86},
    {"Gentoo",       "gentoo",     "\\EFI\\gentoo\\grubx64.efi",           PRISM_OS_LINUX,   138, 118, 224},
    {"NixOS",        "nixos",      "\\EFI\\systemd\\systemd-bootx64.efi",  PRISM_OS_LINUX,   116, 148, 238},
    {"rEFInd",       "efi",        "\\EFI\\refind\\refind_x64.efi",        PRISM_OS_OTHER,   100, 196, 255},
};

static inline uint64_t read_tsc(void) {
    uint32_t lo, hi;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

static uint64_t calibrate_tsc_per_ms(void) {
    uint64_t t0 = read_tsc();
    BS->Stall(10000); /* 10 ms calibration */
    uint64_t t1 = read_tsc();
    uint64_t diff = (t1 > t0) ? (t1 - t0) : 20000000ULL;
    return diff / 10ULL;
}

static uint32_t c_strlen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void c_strcpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = '\0'; }
static void ascii_to_w(const char *s, CHAR16 *d, uint32_t cap) { uint32_t i = 0; while (s[i] && i + 1 < cap) { d[i] = (CHAR16)(unsigned char)s[i]; i++; } d[i] = L'\0'; }
static void append_str(char *d, uint32_t cap, const char *s) { uint32_t n = c_strlen(d), i = 0; while (s[i] && n + 1 < cap) d[n++] = s[i++]; d[n] = '\0'; }
static void append_u32(char *d, uint32_t cap, uint32_t v) {
    char tmp[16]; int k = 0; if (!v) tmp[k++] = '0';
    while (v && k < 15) { tmp[k++] = (char)('0' + (v % 10)); v /= 10; }
    uint32_t n = c_strlen(d); while (k > 0 && n + 1 < cap) d[n++] = tmp[--k]; d[n] = '\0';
}

static int file_exists_on_fs(EFI_FILE_PROTOCOL *root, const CHAR16 *path) {
    EFI_FILE_PROTOCOL *f = NULL;
    if (EFI_ERROR(root->Open(root, &f, (CHAR16 *)path, EFI_FILE_MODE_READ, 0))) return 0;
    f->Close(f); return 1;
}

static EFI_STATUS read_file_on_fs(EFI_FILE_PROTOCOL *root, const CHAR16 *path, uint8_t **buf, uint32_t *size_out, uint32_t max_bytes) {
    EFI_FILE_PROTOCOL *f = NULL;
    EFI_STATUS rc = root->Open(root, &f, (CHAR16 *)path, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(rc)) return rc;
    UINTN info_sz = 0;
    rc = f->GetInfo(f, &gEfiFileInfoGuid, &info_sz, NULL);
    if (rc != EFI_BUFFER_TOO_SMALL) { f->Close(f); return rc; }
    EFI_FILE_INFO *info = NULL;
    rc = BS->AllocatePool(EfiLoaderData, info_sz, (VOID **)&info);
    if (EFI_ERROR(rc)) { f->Close(f); return rc; }
    rc = f->GetInfo(f, &gEfiFileInfoGuid, &info_sz, info);
    if (EFI_ERROR(rc) || info->FileSize == 0 || info->FileSize > max_bytes) { BS->FreePool(info); f->Close(f); return EFI_BAD_BUFFER_SIZE; }
    UINTN fsz = (UINTN)info->FileSize; BS->FreePool(info);
    rc = BS->AllocatePool(EfiLoaderData, fsz + 1, (VOID **)buf);
    if (EFI_ERROR(rc)) { f->Close(f); return rc; }
    rc = f->Read(f, &fsz, *buf); f->Close(f);
    if (EFI_ERROR(rc)) { BS->FreePool(*buf); *buf = NULL; return rc; }
    (*buf)[fsz] = 0; *size_out = (uint32_t)fsz; return EFI_SUCCESS;
}

static EFI_STATUS write_file_on_fs(EFI_FILE_PROTOCOL *root, const CHAR16 *path, const uint8_t *buf, UINTN len) {
    EFI_FILE_PROTOCOL *f = NULL;
    EFI_STATUS rc = root->Open(root, &f, (CHAR16 *)path, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
    if (EFI_ERROR(rc)) return rc;
    UINTN sz = len; rc = f->Write(f, &sz, (VOID *)buf);
    if (!EFI_ERROR(rc)) f->Flush(f);
    f->Close(f); return rc;
}

static void add_entry_unique(BootEntry *entries, uint32_t *count, const BootEntry *cand) {
    if (*count >= MAX_ENTRIES) return;
    for (uint32_t i = 0; i < *count; i++) {
        if (entries[i].kind != cand->kind) continue;
        if (entries[i].fs_handle == cand->fs_handle &&
            (prism_ci_eq(entries[i].loader_ascii, cand->loader_ascii) ||
             (cand->kind == ENTRY_EFI_LOADER && prism_ci_eq(entries[i].label, cand->label)))) return;
    }
    entries[*count] = *cand; (*count)++;
}

static const PrismAssetEntry *find_asset(const PrismAssetHeader *hdr, const char *name) {
    const PrismAssetEntry *tbl = (const PrismAssetEntry *)((const uint8_t *)hdr + sizeof(PrismAssetHeader));
    for (uint16_t i = 0; i < hdr->entry_count; i++) {
        if (prism_ci_eq(tbl[i].name, name)) return &tbl[i];
    }
    return NULL;
}

static uint8_t *unpack_asset(const PrismAssetHeader *hdr, const uint8_t *base, const char *name, uint32_t *out_len) {
    const PrismAssetEntry *ae = find_asset(hdr, name);
    if (!ae) return NULL;
    uint32_t raw_size = prz1_u32(base + ae->offset + 4);
    if (raw_size == 0 || raw_size > 262144) return NULL;
    uint8_t *buf = NULL;
    if (EFI_ERROR(BS->AllocatePool(EfiLoaderData, raw_size, (VOID **)&buf))) return NULL;
    if (!prz1_decompress(base + ae->offset, ae->length, buf, raw_size, out_len)) { BS->FreePool(buf); return NULL; }
    return buf;
}

static void blit_icon_bgra(
    uint8_t *fb, uint32_t fw, uint32_t fh,
    const uint8_t *icon_bgra, uint32_t isz,
    int32_t x, int32_t y, uint32_t dst_sz, int dim
) {
    for (uint32_t dy = 0; dy < dst_sz; dy++) {
        int32_t gy = y + (int32_t)dy;
        if (gy < 0 || gy >= (int32_t)fh) continue;
        uint32_t sy = dy * isz / dst_sz;
        for (uint32_t dx = 0; dx < dst_sz; dx++) {
            int32_t gx = x + (int32_t)dx;
            if (gx < 0 || gx >= (int32_t)fw) continue;
            uint32_t sx = dx * isz / dst_sz;
            const uint8_t *src = icon_bgra + (sy * isz + sx) * 4;
            uint8_t a = dim ? (uint8_t)(src[3] / 2) : src[3];
            if (!a) continue;
            prism_blend_pixel(fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4, src[0], src[1], src[2], a);
        }
    }
}

/* Native HiDPI GOP mode selector: prefer crisp widescreen up to 2560x1440 / 3840x2160. */
static void select_best_gop_mode(EFI_GRAPHICS_OUTPUT_PROTOCOL *g) {
    if (!g || !g->Mode) return;
    UINT32 best = g->Mode->Mode;
    UINT64 best_score = 0;
    for (UINT32 m = 0; m < g->Mode->MaxMode; m++) {
        EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = NULL;
        UINTN bytes = 0;
        if (EFI_ERROR(g->QueryMode(g, m, &bytes, &info)) || !info) continue;
        UINTN x = info->HorizontalResolution, y = info->VerticalResolution;
        FreePool(info);
        if (x < 800 || y < 600 || x > 2560 || y > 1600) continue;
        UINT64 score = (UINT64)x * y;
        /* Favor 16:9 / 16:10 widescreen modes cleanly */
        if (x * 9 == y * 16 || x * 10 == y * 16) score += 500000ULL;
        if (x == 1920 && y == 1080) score += 1000000ULL;
        if (score > best_score) { best_score = score; best = m; }
    }
    if (best != g->Mode->Mode) {
        UINT32 prev = g->Mode->Mode;
        if (EFI_ERROR(g->SetMode(g, best))) g->SetMode(g, prev);
    }
}

static EFI_STATUS reboot_to_firmware(void) {
    UINT64 os_ind = OS_IND_BOOT_TO_FW_UI;
    EFI_STATUS rc = RT->SetVariable(
        L"OsIndications", &gEfiGlobalVarGuid,
        EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS | EFI_VARIABLE_NON_VOLATILE,
        sizeof(os_ind), &os_ind
    );
    if (EFI_ERROR(rc)) return rc;
    RT->ResetSystem(EfiResetWarm, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}

static void play_launch_transition(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *g, uint8_t *fb, uint32_t fw, uint32_t fh,
    const PrismAAFont *f_title, const PrismAAFont *f_ui,
    const BootEntry *e, int theme_id, int reduced_motion, int high_contrast
) {
    if (!g || !fb || !e || e->kind != ENTRY_EFI_LOADER || reduced_motion || high_contrast) return;
    int32_t cx = (int32_t)(fw / 2);
    int32_t cy = (int32_t)(fh / 2) - 42;
    char msg[80]; msg[0] = '\0';
    append_str(msg, sizeof(msg), "Starting ");
    append_str(msg, sizeof(msg), e->label);
    append_str(msg, sizeof(msg), "...");
    int32_t msg_w = prism_aa_width(f_title, msg);

    const char *sub = "Made with love in India  |  Kadiyala Manoj  |  scraper.co.in";
    int32_t sub_w = prism_aa_width(f_ui, sub);

    int32_t bar_w = (int32_t)(fw * 32 / 100);
    if (bar_w < 260) bar_w = 260;
    if (bar_w > 460) bar_w = 460;
    int32_t bar_h = (theme_id == PRISM_THEME_GLYPH) ? 10 : 6;
    int32_t bar_x = ((int32_t)fw - bar_w) / 2;
    int32_t bar_y = cy + 162;

    uint8_t br = (theme_id == PRISM_THEME_GLYPH) ? 8 : ((theme_id == PRISM_THEME_CUPERTINO) ? 11 : 5);
    uint8_t bg = (theme_id == PRISM_THEME_GLYPH) ? 8 : ((theme_id == PRISM_THEME_CUPERTINO) ? 17 : 9);
    uint8_t bb = (theme_id == PRISM_THEME_GLYPH) ? 10 : ((theme_id == PRISM_THEME_CUPERTINO) ? 34 : 24);

    const int frames = 16;
    for (int f = 0; f <= frames; f++) {
        /* Smooth ease-out progress 0..1000 */
        int32_t t = (f * 1000) / frames;
        int32_t inv = 1000 - t;
        int32_t ease = 1000 - (inv * inv) / 1000;

        /* Deep clean obsidian splash canvas */
        for (uint32_t i = 0; i < fw * fh; i++) {
            fb[i * 4 + 0] = bb; fb[i * 4 + 1] = bg; fb[i * 4 + 2] = br; fb[i * 4 + 3] = 255;
        }
        if (theme_id == PRISM_THEME_CHOMP) {
            prism_draw_chomp_track(fb, fw, fh, (int32_t)fh - 90, ease);
            prism_draw_chomp_track(fb, fw, fh, 26, (ease + 500) % 1000);
        } else if (theme_id == PRISM_THEME_NEBULA) {
            prism_draw_3d_warp_strip(fb, fw, fh, 0, 26, ease * 2 % 1000, 72, 232, 255);
            prism_draw_3d_warp_strip(fb, fw, fh, (int32_t)fh - 26, 26, (ease * 2 + 400) % 1000, 255, 86, 210);
        } else if (theme_id == PRISM_THEME_GLYPH) {
            prism_draw_glyph_bar(fb, fw, fh, 0, 4, (ease * 800) / 1000);
            prism_draw_glyph_bar(fb, fw, fh, (int32_t)fh - 4, 4, (1000 - (ease * 800) / 1000) % 1000);
        } else {
            prism_draw_tricolor_bar(fb, fw, fh, 0, 4, ease);
            prism_draw_tricolor_bar(fb, fw, fh, (int32_t)fh - 4, 4, (ease + 500) % 1000);
        }

        /* Zooming & glowing PrismBoot triangle logo! */
        int32_t logo_sz = 26 + (ease * 48) / 1000;
        prism_draw_logo(fb, fw, fh, cx, cy, logo_sz);

        uint8_t txt_a = (uint8_t)(ease * 255 / 1000);
        prism_aa_draw(fb, fw, fh, f_title, cx - msg_w / 2, cy + 96, msg, 255, 255, 255, txt_a);

        /* Progress track */
        int32_t fill_w = (bar_w * ease) / 1000;
        if (theme_id == PRISM_THEME_GLYPH) {
            /* Chunky 8-bit Signal Red LED blocks */
            int32_t seg = 16;
            for (int32_t sx = 0; sx < bar_w; sx += seg) {
                uint8_t sr = (sx < fill_w) ? 255 : 36;
                uint8_t sg = (sx < fill_w) ? 42  : 36;
                uint8_t sb = (sx < fill_w) ? 42  : 42;
                for (int32_t dy = 0; dy < bar_h; dy++) {
                    for (int32_t dx = 0; dx < seg - 3 && sx + dx < bar_w; dx++) {
                        int32_t gx = bar_x + sx + dx, gy = bar_y + dy;
                        if (gx >= 0 && gx < (int32_t)fw && gy >= 0 && gy < (int32_t)fh) {
                            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                            dst[0] = sb; dst[1] = sg; dst[2] = sr; dst[3] = 255;
                        }
                    }
                }
            }
        } else {
            prism_draw_pill(fb, fw, fh, bar_x, bar_y, bar_w, bar_h, 255, 255, 255, 36, 255, 255, 255, 60);
            if (fill_w > 6) {
                for (int32_t dx = 0; dx < fill_w; dx++) {
                    uint32_t pos = (uint32_t)dx * 2000U / (uint32_t)(bar_w > 0 ? bar_w : 1);
                    uint8_t rr, gg, bb2;
                    if (pos < 1000U) {
                        rr = 255; gg = (uint8_t)(153 + (102 * pos) / 1000U); bb2 = (uint8_t)(51 + (204 * pos) / 1000U);
                    } else {
                        uint32_t u = pos - 1000U;
                        rr = (uint8_t)(255 - (236 * u) / 1000U); gg = (uint8_t)(255 - (119 * u) / 1000U); bb2 = (uint8_t)(255 - (247 * u) / 1000U);
                    }
                    for (int32_t dy = 0; dy < bar_h; dy++) {
                        int32_t gx = bar_x + dx, gy = bar_y + dy;
                        if (gx >= 0 && gx < (int32_t)fw && gy >= 0 && gy < (int32_t)fh) {
                            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                            dst[0] = bb2; dst[1] = gg; dst[2] = rr; dst[3] = 255;
                        }
                    }
                }
            }
        }

        prism_aa_draw(fb, fw, fh, f_ui, cx - sub_w / 2, (int32_t)fh - 36, sub, 198, 218, 244, (uint8_t)(ease * 210 / 1000));
        g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, 0, 0, 0, fw, fh, fw * 4);
        BS->Stall(26000); /* ~38 FPS smooth, ~420 ms total */
    }
    BS->Stall(120000);
}

static EFI_STATUS launch_entry(EFI_HANDLE self, const BootEntry *e) {
    if (e->kind == ENTRY_UEFI_SETUP) return reboot_to_firmware();
    if (e->kind == ENTRY_REBOOT) { RT->ResetSystem(EfiResetCold, EFI_SUCCESS, 0, NULL); return EFI_SUCCESS; }
    if (e->kind == ENTRY_POWEROFF) { RT->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL); return EFI_SUCCESS; }
    if (!e->available || !e->fs_handle) return EFI_NOT_FOUND;
    EFI_DEVICE_PATH *path = FileDevicePath(e->fs_handle, (CHAR16 *)e->loader_w);
    if (!path) return EFI_OUT_OF_RESOURCES;
    EFI_HANDLE child = NULL;
    EFI_STATUS rc = BS->LoadImage(FALSE, self, path, NULL, 0, &child);
    FreePool(path);
    if (EFI_ERROR(rc)) return rc;
    return BS->StartImage(child, NULL, NULL);
}

typedef struct {
    int32_t card_w, card_h, gap, start_x, base_y;
    int32_t sel_x, sel_y, box_x, box_y, box_w, box_h;
    uint32_t page, start, visible;
} SceneLayout;

static void compute_layout(uint32_t fw, uint32_t fh, uint32_t count, uint32_t selected, SceneLayout *L) {
    L->page = selected / CARDS_PER_PAGE;
    L->start = L->page * CARDS_PER_PAGE;
    L->visible = (count > L->start) ? (count - L->start) : 0;
    if (L->visible > CARDS_PER_PAGE) L->visible = CARDS_PER_PAGE;
    L->gap = (int32_t)(fw / 56);
    if (L->gap < 14) L->gap = 14;
    if (L->gap > 28) L->gap = 28;
    int32_t margin = (int32_t)(fw / 22);
    if (margin < 24) margin = 24;
    int32_t avail_w = (int32_t)fw - margin * 2 - ((int32_t)L->visible - 1) * L->gap;
    int32_t card_w = (L->visible > 0) ? (avail_w / (int32_t)L->visible) : 260;
    int32_t cap_w = (L->visible <= 2) ? 420 : ((L->visible <= 4) ? 340 : ((L->visible == 5) ? 300 : 256));
    if (card_w > cap_w) card_w = cap_w;
    if (card_w < 150) card_w = 150;
    L->card_w = card_w;
    L->card_h = (int32_t)(L->card_w * 116 / 100);
    int32_t max_h = (int32_t)(fh * 54 / 100);
    if (L->card_h > max_h) L->card_h = max_h;
    if (L->card_h < 220) L->card_h = 220;
    int32_t total_w = (int32_t)L->visible * L->card_w + ((int32_t)L->visible - 1) * L->gap;
    L->start_x = ((int32_t)fw - total_w) / 2;
    L->base_y = (int32_t)(fh / 2) - L->card_h / 2 - 4;
    uint32_t slot = selected - L->start;
    L->sel_x = L->start_x + (int32_t)slot * (L->card_w + L->gap);
    L->sel_y = L->base_y - 16;
    L->box_x = L->sel_x - 36; if (L->box_x < 0) L->box_x = 0;
    L->box_y = L->sel_y - 36; if (L->box_y < 120) L->box_y = 120;
    L->box_w = L->card_w + 72; if (L->box_x + L->box_w > (int32_t)fw) L->box_w = (int32_t)fw - L->box_x;
    L->box_h = L->card_h + 88; if (L->box_y + L->box_h > (int32_t)fh - 118) L->box_h = (int32_t)fh - 118 - L->box_y;
}

static void draw_card_contents(
    uint8_t *buf, const uint8_t *bg_cache, uint32_t fw, uint32_t fh,
    const PrismAssetHeader *hdr, const uint8_t *pak_base, uint8_t *icon_scratch,
    const PrismAAFont *f_card, const PrismAAFont *f_ui,
    const BootEntry *e, int32_t cx, int32_t cy, int32_t cw, int32_t ch,
    int is_sel, int is_default, int high_contrast, int theme_id
) {
    prism_draw_liquid_card_themed(buf, bg_cache, fw, fh, cx, cy, cw, ch,
                                  (theme_id == PRISM_THEME_GLYPH) ? 20 : 28,
                                  e->accent_r, e->accent_g, e->accent_b,
                                  is_sel, high_contrast, !e->available, -1, theme_id);

    if (is_default && e->available && theme_id != PRISM_THEME_GLYPH) {
        if (theme_id == PRISM_THEME_CUPERTINO) {
            prism_draw_pill(buf, fw, fh, cx + cw - 38, cy + 16, 22, 22,
                            255, 255, 255, is_sel ? 235 : 140, 255, 255, 255, 240);
            prism_aa_draw(buf, fw, fh, f_ui, cx + cw - 32, cy + 16, "*", 24, 34, 58, 255);
        } else {
            prism_draw_pill(buf, fw, fh, cx + cw - 40, cy + 16, 24, 24,
                            56, 210, 255, is_sel ? 225 : 130, 220, 252, 255, 235);
            prism_aa_draw(buf, fw, fh, f_ui, cx + cw - 34, cy + 17, "*", 8, 22, 42, 255);
        }
    }

    const PrismAssetEntry *ae = find_asset(hdr, e->icon);
    if (!ae) ae = find_asset(hdr, "linux");
    if (ae && icon_scratch) {
        uint32_t raw_len = 0, cap = (uint32_t)hdr->icon_sz * hdr->icon_sz * 4;
        if (prz1_decompress(pak_base + ae->offset, ae->length, icon_scratch, cap, &raw_len)) {
            /* Bold, crisp OS icon scaled cleanly to fit card above label on both 2-card and 5/6-card rows */
            uint32_t dst_sz = (uint32_t)(cw * 58 / 100);
            int32_t avail_ih = ch - 134;
            if (avail_ih < 64) avail_ih = 64;
            if (dst_sz > (uint32_t)avail_ih) dst_sz = (uint32_t)avail_ih;
            if (dst_sz > 280) dst_sz = 280;
            blit_icon_bgra(buf, fw, fh, icon_scratch, hdr->icon_sz,
                           cx + (cw - (int32_t)dst_sz) / 2,
                           cy + 16 + ((avail_ih - (int32_t)dst_sz) / 2),
                           dst_sz, !e->available);
        }
    }

    const PrismAAFont *lf = (prism_aa_width(f_card, e->label) > cw - 24) ? f_ui : f_card;
    uint8_t tr = 255, tg = 255, tb = 255;
    if (!e->available) { tr = 175; tg = 185; tb = 200; }
    else if (theme_id == PRISM_THEME_GLYPH) { tr = is_sel ? 255 : 228; tg = is_sel ? 255 : 228; tb = is_sel ? 255 : 232; }
    prism_aa_draw(buf, fw, fh, lf, cx + (cw - prism_aa_width(lf, e->label)) / 2, cy + ch - 108,
                  e->label, tr, tg, tb, 255);

    if (!e->available) {
        const char *na = "Unavailable";
        int32_t pw = prism_aa_width(f_ui, na) + 28;
        prism_draw_pill(buf, fw, fh, cx + (cw - pw) / 2, cy + ch - 52, pw, 30, 90, 56, 20, 175, 255, 190, 96, 220);
        prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, na)) / 2, cy + ch - 48, na, 255, 214, 140, 255);
    } else if (is_sel) {
        const char *cta = (e->kind == ENTRY_EFI_LOADER) ? "Press Enter" : "Run Action";
        int32_t pw = prism_aa_width(f_ui, cta) + 40;
        if (theme_id == PRISM_THEME_GLYPH) {
            /* Signature Signal Red pill (#FF2A2A) */
            prism_draw_pill(buf, fw, fh, cx + (cw - pw) / 2, cy + ch - 54, pw, 34, 255, 42, 42, 250, 255, 110, 110, 255);
            prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, cta)) / 2, cy + ch - 48, cta, 255, 255, 255, 255);
        } else if (theme_id == PRISM_THEME_CHOMP) {
            /* Retro Golden Arcade pill (#FFD400) */
            prism_draw_pill(buf, fw, fh, cx + (cw - pw) / 2, cy + ch - 54, pw, 34, 255, 212, 0, 255, 255, 240, 128, 255);
            prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, cta)) / 2, cy + ch - 48, cta, 16, 12, 4, 255);
        } else if (theme_id == PRISM_THEME_NEBULA) {
            /* Electric Cyan HUD pill */
            prism_draw_pill(buf, fw, fh, cx + (cw - pw) / 2, cy + ch - 54, pw, 34, 48, 224, 255, 250, 180, 248, 255, 255);
            prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, cta)) / 2, cy + ch - 48, cta, 4, 18, 36, 255);
        } else if (theme_id == PRISM_THEME_CUPERTINO) {
            /* Sleek frosted pearl pill with crisp dark-slate text */
            prism_draw_pill(buf, fw, fh, cx + (cw - pw) / 2, cy + ch - 54, pw, 34, 248, 250, 255, 252, 255, 255, 255, 255);
            prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, cta)) / 2, cy + ch - 48, cta, 22, 30, 52, 255);
        } else {
            prism_draw_pill(buf, fw, fh, cx + (cw - pw) / 2, cy + ch - 54, pw, 34, 210, 246, 255, 250, 255, 255, 255, 255);
            prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, cta)) / 2, cy + ch - 48, cta, 8, 28, 56, 255);
        }
    } else {
        const char *sub = (e->kind == ENTRY_EFI_LOADER) ? "Verified EFI" : "System tool";
        uint8_t sr = (theme_id == PRISM_THEME_GLYPH) ? 148 : ((theme_id == PRISM_THEME_CUPERTINO) ? 235 : 182);
        uint8_t sg = (theme_id == PRISM_THEME_GLYPH) ? 148 : ((theme_id == PRISM_THEME_CUPERTINO) ? 240 : 206);
        uint8_t sb = (theme_id == PRISM_THEME_GLYPH) ? 156 : ((theme_id == PRISM_THEME_CUPERTINO) ? 250 : 236);
        prism_aa_draw(buf, fw, fh, f_ui, cx + (cw - prism_aa_width(f_ui, sub)) / 2, cy + ch - 46, sub, sr, sg, sb, 218);
    }
}

static void draw_tricolor_credit(uint8_t *fb, uint32_t fw, uint32_t fh, const PrismAAFont *f_ui) {
    const char *credit = "Made with love in India  |  Kadiyala Manoj  |  scraper.co.in  |  MIT / Apache-2.0  |  AS-IS Experimental";
    int32_t cw = prism_aa_width(f_ui, credit);
    int32_t cx = ((int32_t)fw - (cw + 36)) / 2;
    int32_t cy = (int32_t)fh - 31;
    int32_t fx = cx, fy = cy + 3;
    for (int32_t px = 0; px < 24; px++) {
        for (int32_t py = 0; py < 12; py++) {
            int32_t gy = fy + py, gx = fx + px;
            if (gy < 0 || gy >= (int32_t)fh || gx < 0 || gx >= (int32_t)fw) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            if (py < 4) { dst[0] = 51; dst[1] = 153; dst[2] = 255; dst[3] = 255; }
            else if (py < 8) { dst[0] = 255; dst[1] = 255; dst[2] = 255; dst[3] = 255; }
            else { dst[0] = 8; dst[1] = 136; dst[2] = 19; dst[3] = 255; }
        }
    }
    if (fy + 5 >= 0 && fy + 6 < (int32_t)fh) {
        for (int32_t px = 11; px <= 13; px++) {
            uint8_t *dst = fb + ((uint32_t)(fy + 5) * fw + (uint32_t)(fx + px)) * 4;
            dst[0] = 128; dst[1] = 0; dst[2] = 0; dst[3] = 255;
        }
    }
    prism_aa_draw(fb, fw, fh, f_ui, cx + 32, cy, credit, 198, 220, 246, 228);
}

static void bake_scene(
    const uint8_t *bg_cache, uint8_t *static_buf, uint8_t *fb,
    uint32_t fw, uint32_t fh,
    const PrismAssetHeader *hdr, const uint8_t *pak_base, uint8_t *icon_scratch,
    const PrismAAFont *f_title, const PrismAAFont *f_card, const PrismAAFont *f_ui,
    const BootEntry *entries, uint32_t count,
    uint32_t selected, uint32_t default_idx,
    int high_contrast, int reduced_motion, int show_help, int show_about,
    int16_t countdown, uint32_t target_hz, const char *status_banner,
    int theme_id, const SceneLayout *L
) {
    int any_modal = show_help || show_about;
    if (high_contrast) {
        for (uint32_t i = 0; i < fw * fh; i++) {
            static_buf[i * 4 + 0] = 4; static_buf[i * 4 + 1] = 4; static_buf[i * 4 + 2] = 6; static_buf[i * 4 + 3] = 255;
        }
    } else {
        CopyMem(static_buf, (VOID *)bg_cache, (UINTN)fw * fh * 4);
    }

    /* Ultra-clean, calm top header: logo + brand + headline only (extra headroom for Chomp track!) */
    int32_t hy_off = (theme_id == PRISM_THEME_CHOMP) ? 16 : 0;
    int32_t bw = prism_aa_width(f_ui, "P R I S M B O O T");
    int32_t bx = ((int32_t)fw - (bw + 42)) / 2;
    prism_draw_logo(static_buf, fw, fh, bx + 14, 38 + hy_off, 16);
    prism_aa_draw(static_buf, fw, fh, f_ui, bx + 40, 29 + hy_off, "P R I S M B O O T", 226, 240, 255, 250);

    const char *headline = show_about ? "About PrismBoot & Kadiyala Manoj"
                          : show_help ? "All PrismBoot Features & Controls"
                          : (status_banner && status_banner[0]) ? status_banner
                          : (theme_id == PRISM_THEME_CHOMP) ? "READY PLAYER ONE  |  Choose OS"
                          : "Where would you like to start?";
    prism_aa_draw(static_buf, fw, fh, f_title, ((int32_t)fw - prism_aa_width(f_title, headline)) / 2, 72 + hy_off, headline, 255, 255, 255, 255);

    if (show_about) {
        int32_t mw = (int32_t)(fw * 80 / 100); if (mw > 1020) mw = 1020;
        int32_t mh = (int32_t)(fh * 62 / 100);
        int32_t mx = ((int32_t)fw - mw) / 2, my = 176;
        prism_draw_liquid_card(static_buf, bg_cache, fw, fh, mx, my, mw, mh, 28, 255, 153, 51, 1, high_contrast, 0, 280);
        const char *dev = "Developer: Kadiyala Manoj   |   Made with love in India   |   scraper.co.in   |   MIT / Apache-2.0";
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, dev)) / 2, my + 24, dev, 255, 212, 142, 255);
        prism_aa_draw(static_buf, fw, fh, f_ui, mx + 44, my + 60, "PROBLEMS WE SOLVE  ->  PRISMBOOT SOLUTIONS", 145, 232, 255, 255);
        const char *probs[] = {
            "1. Windows updates hide Linux?", "2. Double boot menu on Linux?",
            "3. Fear of breaking boot?",      "4. Slow or blurry boot screen?",
            "5. Clock drift & Wi-Fi/BT drop?", "6. Multi-distro & extra drives?",
        };
        const char *sols[] = {
            "Keeps fallback safe + CRC32 bounded update routing (state.bin)",
            "Hidden GRUB handoff (Shift/Esc always opens recovery GRUB)",
            "Auto-backup, syntax check, one-click Restore, never deletes OS",
            "Pre-baked 60/30/20 Hz adaptive Glass + HiDPI + High Contrast (C)",
            "UTC clock check + auto-reconnect after sign-in (OS companion)",
            "Auto-scans 20+ Linux distros & Windows + custom prism.conf",
        };
        int32_t rh = (mh - 178) / 6;
        for (int i = 0; i < 6; i++) {
            prism_aa_draw(static_buf, fw, fh, f_ui, mx + 44, my + 92 + i * rh, probs[i], 255, 198, 130, 255);
            prism_aa_draw(static_buf, fw, fh, f_ui, mx + 336, my + 92 + i * rh, sols[i], 232, 244, 255, 255);
        }
        const char *inv1 = "OPEN INVITATION: Help make PrismBoot better! Add distros, icons, translations, or features:";
        const char *inv2 = "github.com/torislove/PrismBoot   |   Razorpay: scraper.co.in/pricing/   |   A / Esc to close";
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, inv1)) / 2, my + mh - 68, inv1, 150, 245, 185, 255);
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, inv2)) / 2, my + mh - 40, inv2, 198, 226, 255, 245);
    } else if (show_help) {
        int32_t mw = (int32_t)(fw * 3 / 4); if (mw > 960) mw = 960;
        int32_t mh = (int32_t)(fh * 58 / 100);
        int32_t mx = ((int32_t)fw - mw) / 2, my = 186;
        prism_draw_liquid_card(static_buf, bg_cache, fw, fh, mx, my, mw, mh, 28, 96, 200, 255, 1, high_contrast, 0, 280);
        const char *lc[] = {"Arrows / Mouse", "Enter / Click", "Tab", "H", "A", "C", "M", "T / G", "F / R / P", "Esc"};
        const char *rc[] = {
            "Select OS or move pointer across cards",
            "Start selected system (or run utility action)",
            "Switch between OS cards & utility tools page",
            "Toggle this features & recovery guide",
            "About developer, problems/solutions & contribute",
            "Toggle High Contrast accessibility mode",
            "Toggle adaptive motion & specular sheen",
            "Safe text fallback / retry graphics mode",
            "UEFI Setup / Restart / Power off cleanly",
            "Close modal or exit back to firmware",
        };
        int32_t rh = (mh - 108) / 10;
        for (int i = 0; i < 10; i++) {
            prism_aa_draw(static_buf, fw, fh, f_ui, mx + 44, my + 26 + i * rh, lc[i], 145, 232, 255, 255);
            prism_aa_draw(static_buf, fw, fh, f_ui, mx + 224, my + 26 + i * rh, rc[i], 235, 244, 255, 255);
        }
        const char *sub = "Install Windows/Linux Companion from github.com/torislove/PrismBoot for Wi-Fi, BT & updates.";
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, sub)) / 2, my + mh - 38, sub, 165, 232, 200, 245);
    } else {
        /* Draw unselected cards into static_buf; selected card baked into fb copy so animation is instant! */
        for (uint32_t i = 0; i < L->visible; i++) {
            uint32_t idx = L->start + i;
            if (idx == selected) continue;
            int32_t cx = L->start_x + (int32_t)i * (L->card_w + L->gap);
            draw_card_contents(static_buf, bg_cache, fw, fh, hdr, pak_base, icon_scratch,
                               f_card, f_ui, &entries[idx], cx, L->base_y + 8, L->card_w, L->card_h,
                               0, idx == default_idx, high_contrast, theme_id);
        }
        /* Page pill merged cleanly into bottom status bar above dock */
    }

    if (!any_modal) {
        /* Single calm status pill cleanly grouped at the bottom above the dock */
        char sp[160]; sp[0] = '\0';
        append_u32(sp, sizeof(sp), count);
        append_str(sp, sizeof(sp), " entries  |  ");
        if (countdown > 0) { append_str(sp, sizeof(sp), "Start in "); append_u32(sp, sizeof(sp), (uint32_t)countdown); append_str(sp, sizeof(sp), "s"); }
        else append_str(sp, sizeof(sp), "Wait mode");
        append_str(sp, sizeof(sp), "  |  ");
        append_str(sp, sizeof(sp), (theme_id == PRISM_THEME_CUPERTINO) ? "Cupertino Pro  |  "
                                 : (theme_id == PRISM_THEME_GLYPH) ? "Glyph 8-Bit  |  "
                                 : (theme_id == PRISM_THEME_CHOMP) ? "Chomp Arcade  |  "
                                 : (theme_id == PRISM_THEME_NEBULA) ? "Nebula 3D Warp  |  "
                                 : "Aurora Glass  |  ");
        if (reduced_motion) append_str(sp, sizeof(sp), "Static");
        else { append_u32(sp, sizeof(sp), target_hz); append_str(sp, sizeof(sp), " Hz"); }
        if (count > CARDS_PER_PAGE) {
            uint32_t pages = (count + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE;
            append_str(sp, sizeof(sp), "  |  Page ");
            append_u32(sp, sizeof(sp), L->page + 1);
            append_str(sp, sizeof(sp), "/");
            append_u32(sp, sizeof(sp), pages);
        }
        if (high_contrast) append_str(sp, sizeof(sp), "  |  High Contrast");

        int32_t spw = prism_aa_width(f_ui, sp) + 34;
        int32_t spy = (int32_t)fh - 110;
        prism_draw_pill(static_buf, fw, fh, ((int32_t)fw - spw) / 2, spy, spw, 28,
                        high_contrast ? 20 : 12, high_contrast ? 20 : 28, high_contrast ? 20 : 58, 178,
                        high_contrast ? 255 : 145, high_contrast ? 255 : 215, high_contrast ? 0 : 255, 165);
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, sp)) / 2, spy + 4, sp, 214, 240, 255, 255);
    }

    /* Unified ultra-sleek Floating Glass Dock Bar (replaces 12 noisy bubbles!) */
    const char *dock_txt = (theme_id == PRISM_THEME_GLYPH)
        ? "ARROWS MOVE   |   ENTER START   |   S THEME   |   H HELP   |   A ABOUT   |   F UEFI   |   R REBOOT   |   P OFF   |   ESC"
        : "Arrows Move   |   Enter Start   |   S Theme   |   H Help   |   A About   |   C Contrast   |   F UEFI   |   R Reboot   |   P Off";
    int32_t dtw = prism_aa_width(f_ui, dock_txt) + 46;
    if (dtw > (int32_t)fw - 28) dtw = (int32_t)fw - 28;
    int32_t dx = ((int32_t)fw - dtw) / 2, dy = (int32_t)fh - 74;
    if (theme_id == PRISM_THEME_GLYPH && !high_contrast) {
        prism_draw_pill(static_buf, fw, fh, dx, dy, dtw, 34, 18, 18, 22, 232, 82, 82, 92, 225);
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, dock_txt)) / 2, dy + 8, dock_txt, 232, 232, 240, 255);
    } else if (theme_id == PRISM_THEME_CUPERTINO && !high_contrast) {
        prism_draw_pill(static_buf, fw, fh, dx, dy, dtw, 34, 24, 30, 48, 152, 240, 244, 255, 165);
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, dock_txt)) / 2, dy + 8, dock_txt, 242, 246, 255, 255);
    } else {
        prism_draw_pill(static_buf, fw, fh, dx, dy, dtw, 34,
                        high_contrast ? 18 : 12, high_contrast ? 18 : 24, high_contrast ? 18 : 50, 178,
                        high_contrast ? 255 : 150, high_contrast ? 255 : 210, high_contrast ? 0 : 255, 155);
        prism_aa_draw(static_buf, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, dock_txt)) / 2, dy + 8, dock_txt, 236, 244, 255, 255);
    }
    draw_tricolor_credit(static_buf, fw, fh, f_ui);
    if (!high_contrast) {
        if (theme_id == PRISM_THEME_CHOMP) {
            prism_draw_chomp_track(static_buf, fw, fh, 18, 120);
        } else if (theme_id == PRISM_THEME_NEBULA) {
            prism_draw_3d_warp_strip(static_buf, fw, fh, 0, 14, 0, 72, 232, 255);
            prism_draw_3d_warp_strip(static_buf, fw, fh, (int32_t)fh - 14, 14, 400, 255, 86, 210);
        } else if (theme_id == PRISM_THEME_GLYPH) {
            prism_draw_glyph_bar(static_buf, fw, fh, 0, 4, 0);
            prism_draw_glyph_bar(static_buf, fw, fh, (int32_t)fh - 4, 4, 500);
        } else {
            prism_draw_tricolor_bar(static_buf, fw, fh, 0, 5, 0);
            prism_draw_tricolor_bar(static_buf, fw, fh, (int32_t)fh - 5, 5, 500);
        }
    }

    /* Copy static backdrop into fb, then bake selected card onto fb + cache! */
    CopyMem(fb, static_buf, (UINTN)fw * fh * 4);
    if (!any_modal && L->visible > 0) {
        draw_card_contents(fb, bg_cache, fw, fh, hdr, pak_base, icon_scratch,
                           f_card, f_ui, &entries[selected], L->sel_x, L->sel_y, L->card_w, L->card_h,
                           1, selected == default_idx, high_contrast, theme_id);
    }
}

EFI_STATUS efi_main(EFI_HANDLE self, EFI_SYSTEM_TABLE *st) {
    InitializeLib(self, st);
    EFI_LOADED_IMAGE *me = NULL;
    BS->HandleProtocol(self, &LoadedImageProtocol, (VOID **)&me);

    PrismConf conf; prism_conf_defaults(&conf);
    PrismState update_state; int has_state = 0;
    EFI_FILE_PROTOCOL *self_root = NULL;

    if (me && me->DeviceHandle) {
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *self_fs = NULL;
        if (!EFI_ERROR(BS->HandleProtocol(me->DeviceHandle, &gEfiSimpleFsGuid, (VOID **)&self_fs)) &&
            !EFI_ERROR(self_fs->OpenVolume(self_fs, &self_root))) {
            uint8_t *cbuf = NULL; uint32_t clen = 0;
            if (!EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\prism.conf", &cbuf, &clen, 16384))) {
                prism_conf_parse((const char *)cbuf, clen, &conf); BS->FreePool(cbuf);
            }
            /* theme.cfg overrides conf.theme cleanly so pressing S in UEFI persists forever without touching custom entries */
            uint8_t *tbuf = NULL; uint32_t tlen = 0;
            if (!EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\theme.cfg", &tbuf, &tlen, 256))) {
                PrismConf tconf; prism_conf_parse((const char *)tbuf, tlen, &tconf);
                conf.theme = tconf.theme; BS->FreePool(tbuf);
            } else if (!EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBootTest\\theme.cfg", &tbuf, &tlen, 256))) {
                PrismConf tconf; prism_conf_parse((const char *)tbuf, tlen, &tconf);
                conf.theme = tconf.theme; BS->FreePool(tbuf);
            }
            uint8_t *sbuf = NULL; uint32_t slen = 0;
            if (!EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\state.bin", &sbuf, &slen, 512)) && slen == PRISM_STATE_SIZE) {
                CopyMem(&update_state, sbuf, PRISM_STATE_SIZE);
                has_state = prism_state_validate(&update_state); BS->FreePool(sbuf);
            }
            if (!has_state && !EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\state.bak", &sbuf, &slen, 512)) && slen == PRISM_STATE_SIZE) {
                CopyMem(&update_state, sbuf, PRISM_STATE_SIZE);
                has_state = prism_state_validate(&update_state); BS->FreePool(sbuf);
            }
        }
    }

    BootEntry entries[MAX_ENTRIES]; uint32_t entry_count = 0;
    for (uint8_t c = 0; c < conf.entry_count; c++) {
        if (conf.entries[c].hidden && !conf.show_hidden) continue;
        BootEntry be; ZeroMem(&be, sizeof(be));
        c_strcpy(be.label, sizeof(be.label), conf.entries[c].label);
        c_strcpy(be.icon, sizeof(be.icon), conf.entries[c].icon);
        c_strcpy(be.loader_ascii, sizeof(be.loader_ascii), conf.entries[c].loader);
        ascii_to_w(be.loader_ascii, be.loader_w, 64);
        be.os_kind = prism_ci_eq(be.icon, "windows") ? PRISM_OS_WINDOWS : PRISM_OS_LINUX;
        be.accent_r = 90; be.accent_g = 190; be.accent_b = 255;
        be.kind = ENTRY_EFI_LOADER; be.available = 0;
        add_entry_unique(entries, &entry_count, &be);
    }

    UINTN handle_count = 0; EFI_HANDLE *handles = NULL;
    if (conf.auto_detect && !EFI_ERROR(BS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFsGuid, NULL, &handle_count, &handles))) {
        for (UINTN h = 0; h < handle_count; h++) {
            EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = NULL; EFI_FILE_PROTOCOL *vol = NULL;
            if (EFI_ERROR(BS->HandleProtocol(handles[h], &gEfiSimpleFsGuid, (VOID **)&fs))) continue;
            if (EFI_ERROR(fs->OpenVolume(fs, &vol))) continue;
            for (uint32_t k = 0; k < sizeof(kKnownLoaders) / sizeof(kKnownLoaders[0]); k++) {
                CHAR16 wpath[64]; ascii_to_w(kKnownLoaders[k].loader, wpath, 64);
                if (!file_exists_on_fs(vol, wpath)) continue;
                int matched = 0;
                for (uint32_t e = 0; e < entry_count; e++) {
                    if (!entries[e].available && prism_ci_eq(entries[e].loader_ascii, kKnownLoaders[k].loader)) {
                        entries[e].fs_handle = handles[h]; entries[e].available = 1; matched = 1;
                    }
                }
                if (!matched) {
                    BootEntry be; ZeroMem(&be, sizeof(be));
                    c_strcpy(be.label, sizeof(be.label), kKnownLoaders[k].label);
                    c_strcpy(be.icon, sizeof(be.icon), kKnownLoaders[k].icon);
                    c_strcpy(be.loader_ascii, sizeof(be.loader_ascii), kKnownLoaders[k].loader);
                    ascii_to_w(be.loader_ascii, be.loader_w, 64);
                    be.fs_handle = handles[h]; be.os_kind = kKnownLoaders[k].os_kind;
                    be.accent_r = kKnownLoaders[k].r; be.accent_g = kKnownLoaders[k].g; be.accent_b = kKnownLoaders[k].b;
                    be.kind = ENTRY_EFI_LOADER; be.available = 1;
                    add_entry_unique(entries, &entry_count, &be);
                }
            }
            vol->Close(vol);
        }
        BS->FreePool(handles);
    }

    {
        BootEntry fw_e; ZeroMem(&fw_e, sizeof(fw_e));
        c_strcpy(fw_e.label, sizeof(fw_e.label), "UEFI Setup"); c_strcpy(fw_e.icon, sizeof(fw_e.icon), "efi");
        fw_e.accent_r = 56; fw_e.accent_g = 189; fw_e.accent_b = 248; fw_e.kind = ENTRY_UEFI_SETUP; fw_e.available = 1;
        add_entry_unique(entries, &entry_count, &fw_e);
        BootEntry rb_e; ZeroMem(&rb_e, sizeof(rb_e));
        c_strcpy(rb_e.label, sizeof(rb_e.label), "Restart"); c_strcpy(rb_e.icon, sizeof(rb_e.icon), "restart");
        rb_e.accent_r = 34; rb_e.accent_g = 197; rb_e.accent_b = 94; rb_e.kind = ENTRY_REBOOT; rb_e.available = 1;
        add_entry_unique(entries, &entry_count, &rb_e);
        BootEntry po_e; ZeroMem(&po_e, sizeof(po_e));
        c_strcpy(po_e.label, sizeof(po_e.label), "Power off"); c_strcpy(po_e.icon, sizeof(po_e.icon), "shutdown");
        po_e.accent_r = 239; po_e.accent_g = 68; po_e.accent_b = 68; po_e.kind = ENTRY_POWEROFF; po_e.available = 1;
        add_entry_unique(entries, &entry_count, &po_e);
    }

    const char *status_banner = NULL;
    if (has_state && prism_state_is_active(&update_state)) {
        for (uint32_t i = 0; i < entry_count; i++) {
            if (entries[i].available && prism_ci_eq(entries[i].loader_ascii, update_state.loader_path)) {
                EFI_INPUT_KEY k;
                if (!EFI_ERROR(st->ConIn->ReadKeyStroke(st->ConIn, &k))) { status_banner = "Update auto-boot paused by keypress"; break; }
                if (prism_state_step(&update_state) && self_root) {
                    write_file_on_fs(self_root, L"\\EFI\\PrismBoot\\state.bin", (const uint8_t *)&update_state, PRISM_STATE_SIZE);
                    EFI_STATUS lrc = launch_entry(self, &entries[i]);
                    if (!EFI_ERROR(lrc)) return lrc;
                    status_banner = "Update loader failed -- choose manually";
                }
                break;
            }
        }
        if (!status_banner) status_banner = "Update status unknown -- review options";
    } else if (has_state && (update_state.flags & PRISM_FLAG_RECOVERY_PAUSED)) {
        status_banner = "Update paused for recovery";
    }

    uint32_t selected = 0, default_idx = 0;
    if (conf.default_entry[0]) {
        for (uint32_t i = 0; i < entry_count; i++) {
            if (prism_ci_eq(entries[i].label, conf.default_entry)) { selected = default_idx = i; break; }
        }
    }

    EFI_GRAPHICS_OUTPUT_PROTOCOL *g = NULL;
    uint32_t fw = 0, fh = 0;
    uint8_t *bg_cache = NULL, *static_buf = NULL, *fb = NULL, *sel_sprite = NULL, *icon_scratch = NULL;
    uint8_t *font_b36_buf = NULL, *font_b26_buf = NULL, *font_r17_buf = NULL;
    PrismAAFont f_title, f_card, f_ui;
    ZeroMem(&f_title, sizeof(f_title)); ZeroMem(&f_card, sizeof(f_card)); ZeroMem(&f_ui, sizeof(f_ui));
    int graphics = 0, high_contrast = conf.high_contrast, reduced_motion = conf.reduced_motion;
    int theme_id = conf.theme;
    uint8_t *aurora_raw = NULL;
    int show_help = 0, show_about = 0;
    int16_t countdown = conf.timeout;
    const PrismAssetHeader *hdr = (const PrismAssetHeader *)_binary_art_pak_start;

    if (!conf.text_mode &&
        !EFI_ERROR(BS->LocateProtocol(&GraphicsOutputProtocol, NULL, (VOID **)&g)) &&
        g && g->Mode &&
        hdr->magic[0] == 'P' && hdr->magic[1] == 'R' && hdr->magic[2] == 'M' && hdr->magic[3] == 'A') {
        select_best_gop_mode(g);
        if (g->Mode->Info) {
            fw = g->Mode->Info->HorizontalResolution;
            fh = g->Mode->Info->VerticalResolution;
        }
        if (fw >= 640 && fh >= 480 && fw <= 7680 && fh <= 4320) {
            UINTN fb_bytes = (UINTN)fw * fh * 4;
            uint32_t bg_raw_cap = (uint32_t)hdr->back_w * hdr->back_h * 3;
            uint8_t *bg_raw = NULL;
            uint32_t l36 = 0, l26 = 0, l17 = 0;
            font_b36_buf = unpack_asset(hdr, _binary_art_pak_start, "@font_bold36", &l36);
            font_b26_buf = unpack_asset(hdr, _binary_art_pak_start, "@font_bold26", &l26);
            font_r17_buf = unpack_asset(hdr, _binary_art_pak_start, "@font_reg17", &l17);
            if (font_b36_buf && font_b26_buf && font_r17_buf &&
                prism_aa_font_init(&f_title, font_b36_buf, l36) &&
                prism_aa_font_init(&f_card, font_b26_buf, l26) &&
                prism_aa_font_init(&f_ui, font_r17_buf, l17) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, fb_bytes, (VOID **)&bg_cache)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, fb_bytes, (VOID **)&static_buf)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, fb_bytes, (VOID **)&fb)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, fb_bytes, (VOID **)&sel_sprite)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, bg_raw_cap, (VOID **)&bg_raw)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, (UINTN)hdr->icon_sz * hdr->icon_sz * 4, (VOID **)&icon_scratch))) {
                uint32_t out_len = 0;
                const uint8_t *bg_pak = _binary_art_pak_start + sizeof(PrismAssetHeader) + hdr->entry_count * sizeof(PrismAssetEntry);
                if (prz1_decompress(bg_pak, hdr->back_len, bg_raw, bg_raw_cap, &out_len)) {
                    aurora_raw = bg_raw; bg_raw = NULL;
                    if (theme_id == PRISM_THEME_CUPERTINO) prism_render_cupertino_backdrop(bg_cache, fw, fh);
                    else if (theme_id == PRISM_THEME_GLYPH) prism_render_glyph_backdrop(bg_cache, fw, fh);
                    else if (theme_id == PRISM_THEME_CHOMP) prism_render_chomp_backdrop(bg_cache, fw, fh);
                    else if (theme_id == PRISM_THEME_NEBULA) prism_render_nebula_backdrop(bg_cache, fw, fh);
                    else prism_render_backdrop_rgb(aurora_raw, hdr->back_w, hdr->back_h, bg_cache, fw, fh);
                    graphics = 1;
                }
            }
            if (bg_raw) BS->FreePool(bg_raw);
        }
    }

    /* Optional mouse / touchpad pointer protocol */
    EFI_SIMPLE_POINTER_PROTOCOL *mouse = NULL;
    BS->LocateProtocol(&SimplePointerProtocol, NULL, (VOID **)&mouse);
    int32_t mouse_x = (int32_t)(fw / 2), mouse_y = (int32_t)(fh / 2);

    /* Adaptive Refresh-Rate Governor (60 / 30 / 20 Hz auto-tuned to real hardware!) */
    uint64_t tsc_per_ms = calibrate_tsc_per_ms();
    uint32_t target_hz = 60;
    uint64_t period_100ns = 166667ULL; /* 16.6 ms (60 Hz) */
    EFI_EVENT timer = NULL;
    BS->CreateEvent(EVT_TIMER, TPL_APPLICATION, NULL, NULL, &timer);
    BS->SetTimer(timer, TimerPeriodic, period_100ns);

    SceneLayout L; ZeroMem(&L, sizeof(L));
    int full_bake = 1, sheen_phase = 0, sec_accum_ms = 0;

    for (;;) {
        if (full_bake) {
            if (graphics && fb && bg_cache && static_buf) {
                compute_layout(fw, fh, entry_count, selected, &L);
                bake_scene(bg_cache, static_buf, fb, fw, fh, hdr, _binary_art_pak_start, icon_scratch,
                           &f_title, &f_card, &f_ui, entries, entry_count, selected, default_idx,
                           high_contrast, reduced_motion, show_help, show_about,
                           countdown, target_hz, status_banner, theme_id, &L);
                /* Save baked frame (without sheen) for instant zero-math 60 Hz animation! */
                CopyMem(sel_sprite, fb, (UINTN)fw * fh * 4);
                uint64_t b0 = read_tsc();
                g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, 0, 0, 0, fw, fh, fw * 4);
                uint64_t b_ms = (read_tsc() - b0) / (tsc_per_ms ? tsc_per_ms : 1);
                /* Adapt target Hz honestly to real GOP speed */
                uint32_t new_hz = (b_ms <= 9) ? 60 : ((b_ms <= 22) ? 30 : 20);
                if (new_hz != target_hz) {
                    target_hz = new_hz;
                    period_100ns = (target_hz == 60) ? 166667ULL : ((target_hz == 30) ? 333333ULL : 500000ULL);
                    BS->SetTimer(timer, TimerPeriodic, period_100ns);
                }
            } else {
                st->ConOut->ClearScreen(st->ConOut);
                Print(L"PRISMBOOT v1.0  |  Made with love in India  |  Kadiyala Manoj  |  scraper.co.in\r\n");
                if (status_banner) Print(L"%a\r\n", status_banner);
                Print(L"\r\n");
                for (uint32_t i = 0; i < entry_count; i++) {
                    Print(L" %s %a%s\r\n", (i == selected) ? L">" : L" ",
                          entries[i].label, entries[i].available ? L"" : L" (Unavailable)");
                }
                Print(L"\r\nArrows: choose  Enter: start  F: UEFI  R: reboot  P: off  Esc: exit\r\n");
            }
            full_bake = 0;
        }

        EFI_EVENT wait_list[2] = {st->ConIn->WaitForKey, timer};
        UINTN idx = 0;
        BS->WaitForEvent(2, wait_list, &idx);

        /* Poll optional mouse click/hover cleanly without blocking keyboard */
        if (mouse && graphics && !show_help && !show_about) {
            EFI_SIMPLE_POINTER_STATE ms;
            if (!EFI_ERROR(mouse->GetState(mouse, &ms))) {
                mouse_x += (int32_t)(ms.RelativeMovementX / 4096);
                mouse_y += (int32_t)(ms.RelativeMovementY / 4096);
                if (mouse_x < 0) mouse_x = 0;
                if (mouse_x >= (int32_t)fw) mouse_x = (int32_t)fw - 1;
                if (mouse_y < 0) mouse_y = 0;
                if (mouse_y >= (int32_t)fh) mouse_y = (int32_t)fh - 1;
                for (uint32_t i = 0; i < L.visible; i++) {
                    int32_t cx = L.start_x + (int32_t)i * (L.card_w + L.gap);
                    if (mouse_x >= cx && mouse_x < cx + L.card_w && mouse_y >= L.base_y - 16 && mouse_y < L.base_y + L.card_h + 16) {
                        uint32_t hit = L.start + i;
                        if (hit != selected) { selected = hit; full_bake = 1; }
                        if (ms.LeftButton) {
                            play_launch_transition(g, fb, fw, fh, &f_title, &f_ui, &entries[selected], theme_id, reduced_motion, high_contrast);
                            EFI_STATUS lrc = launch_entry(self, &entries[selected]);
                            if (!EFI_ERROR(lrc)) return lrc;
                            status_banner = "Could not start selected system";
                            full_bake = 1;
                        }
                    }
                }
            }
        }

        if (idx == 1) {
            uint32_t frame_ms = (target_hz == 60) ? 17 : ((target_hz == 30) ? 33 : 50);
            sec_accum_ms += (int)frame_ms;
            if (sec_accum_ms >= 1000) {
                sec_accum_ms = 0;
                if (countdown > 0 && !show_help && !show_about) {
                    countdown--;
                    full_bake = 1;
                    if (countdown == 0) {
                        play_launch_transition(g, fb, fw, fh, &f_title, &f_ui, &entries[selected], theme_id, reduced_motion, high_contrast);
                        EFI_STATUS lrc = launch_entry(self, &entries[selected]);
                        if (!EFI_ERROR(lrc)) return lrc;
                        status_banner = "Could not start selected system";
                        countdown = -1;
                    }
                }
            }
            /* Ultra-fast pre-baked dirty-rect specular sheen sweep + animated India tricolor bars! */
            if (graphics && !reduced_motion && !high_contrast && !full_bake) {
                sheen_phase = (sheen_phase + (target_hz == 60 ? 9 : (target_hz == 30 ? 18 : 27))) % 1000;
                if (theme_id == PRISM_THEME_CHOMP) {
                    /* LIVE 60 FPS CHOMP MUNCHING PELLETS + 2 CHASING GHOSTS! */
                    prism_draw_chomp_track(fb, fw, fh, 18, sheen_phase);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, 1, 0, 1, fw, 34, fw * 4);
                } else if (theme_id == PRISM_THEME_NEBULA) {
                    /* LIVE 60 FPS 3D WARP STAR STREAKS! */
                    prism_draw_3d_warp_strip(fb, fw, fh, 0, 14, sheen_phase, 72, 232, 255);
                    prism_draw_3d_warp_strip(fb, fw, fh, (int32_t)fh - 14, 14, (sheen_phase + 400) % 1000, 255, 86, 210);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, 0, 0, 0, fw, 14, fw * 4);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, (UINTN)(fh - 14), 0, (UINTN)(fh - 14), fw, 14, fw * 4);
                } else if (theme_id == PRISM_THEME_GLYPH) {
                    /* LIVE 60 FPS 8-BIT SIGNAL RED LED SCANNER + 3D WARP DOTS! */
                    prism_draw_glyph_bar(fb, fw, fh, 0, 4, sheen_phase);
                    prism_draw_glyph_bar(fb, fw, fh, (int32_t)fh - 4, 4, (sheen_phase + 500) % 1000);
                    prism_draw_3d_warp_strip(fb, fw, fh, 4, 10, sheen_phase, 255, 58, 58);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, 0, 0, 0, fw, 14, fw * 4);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, (UINTN)(fh - 4), 0, (UINTN)(fh - 4), fw, 4, fw * 4);
                } else {
                    prism_draw_tricolor_bar(fb, fw, fh, 0, 5, sheen_phase);
                    prism_draw_tricolor_bar(fb, fw, fh, (int32_t)fh - 5, 5, (sheen_phase + 500) % 1000);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, 0, 0, 0, fw, 5, fw * 4);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo, 0, (UINTN)(fh - 5), 0, (UINTN)(fh - 5), fw, 5, fw * 4);
                }
                if (!show_help && !show_about && L.visible > 0 && theme_id != PRISM_THEME_GLYPH && theme_id != PRISM_THEME_CHOMP) {
                    for (int32_t row = L.sel_y; row < L.sel_y + L.card_h; row++) {
                        if (row < 0 || row >= (int32_t)fh) continue;
                        UINTN off = ((UINTN)row * fw + (UINTN)L.sel_x) * 4;
                        CopyMem(fb + off, sel_sprite + off, (UINTN)L.card_w * 4);
                    }
                    prism_apply_fast_sheen(fb, fw, fh, L.sel_x, L.sel_y, L.card_w, L.card_h, 28, sheen_phase);
                    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)fb, EfiBltBufferToVideo,
                           (UINTN)L.sel_x, (UINTN)L.sel_y, (UINTN)L.sel_x, (UINTN)L.sel_y,
                           (UINTN)L.card_w, (UINTN)L.card_h, fw * 4);
                }
            }
            continue;
        }

        EFI_INPUT_KEY key;
        if (EFI_ERROR(st->ConIn->ReadKeyStroke(st->ConIn, &key))) continue;
        if (countdown > 0) { countdown = -1; full_bake = 1; }

        if (key.UnicodeChar == 'h' || key.UnicodeChar == 'H') { show_help = !show_help; show_about = 0; full_bake = 1; continue; }
        if (key.UnicodeChar == 'a' || key.UnicodeChar == 'A') { show_about = !show_about; show_help = 0; full_bake = 1; continue; }
        if (show_help || show_about) {
            if (key.ScanCode == SCAN_ESC) { show_help = 0; show_about = 0; full_bake = 1; }
            continue;
        }
        if (key.ScanCode == SCAN_ESC) { st->ConOut->ClearScreen(st->ConOut); break; }
        if (key.ScanCode == SCAN_LEFT || key.ScanCode == SCAN_UP) {
            selected = (selected + entry_count - 1) % entry_count; full_bake = 1;
        } else if (key.ScanCode == SCAN_RIGHT || key.ScanCode == SCAN_DOWN) {
            selected = (selected + 1) % entry_count; full_bake = 1;
        } else if (key.UnicodeChar == 9 || key.ScanCode == SCAN_PAGE_DOWN) {
            uint32_t pages = (entry_count + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE;
            selected = (((selected / CARDS_PER_PAGE) + 1) % pages) * CARDS_PER_PAGE; full_bake = 1;
        } else if (key.ScanCode == SCAN_PAGE_UP) {
            uint32_t pages = (entry_count + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE;
            selected = (((selected / CARDS_PER_PAGE) + pages - 1) % pages) * CARDS_PER_PAGE; full_bake = 1;
        } else if (key.UnicodeChar == 's' || key.UnicodeChar == 'S') {
            theme_id = (theme_id + 1) % PRISM_THEME_COUNT;
            if (graphics && bg_cache) {
                if (theme_id == PRISM_THEME_CUPERTINO) prism_render_cupertino_backdrop(bg_cache, fw, fh);
                else if (theme_id == PRISM_THEME_GLYPH) prism_render_glyph_backdrop(bg_cache, fw, fh);
                else if (theme_id == PRISM_THEME_CHOMP) prism_render_chomp_backdrop(bg_cache, fw, fh);
                else if (theme_id == PRISM_THEME_NEBULA) prism_render_nebula_backdrop(bg_cache, fw, fh);
                else if (aurora_raw) prism_render_backdrop_rgb(aurora_raw, hdr->back_w, hdr->back_h, bg_cache, fw, fh);
            }
            /* Persist theme choice safely to fixed-width theme.cfg so it survives reboot! */
            if (self_root) {
                const uint8_t *tstr = (theme_id == PRISM_THEME_CUPERTINO) ? (const uint8_t *)"theme = cupertino   \n"
                                    : (theme_id == PRISM_THEME_GLYPH)     ? (const uint8_t *)"theme = glyph-matrix\n"
                                    : (theme_id == PRISM_THEME_CHOMP)     ? (const uint8_t *)"theme = chomp-arcade\n"
                                    : (theme_id == PRISM_THEME_NEBULA)    ? (const uint8_t *)"theme = nebula-warp \n"
                                    :                                       (const uint8_t *)"theme = aurora      \n";
                write_file_on_fs(self_root, L"\\EFI\\PrismBoot\\theme.cfg", tstr, 21);
                write_file_on_fs(self_root, L"\\EFI\\PrismBootTest\\theme.cfg", tstr, 21);
            }
            full_bake = 1;
        } else if (key.UnicodeChar == 'c' || key.UnicodeChar == 'C') {
            high_contrast = !high_contrast; full_bake = 1;
        } else if (key.UnicodeChar == 'm' || key.UnicodeChar == 'M') {
            reduced_motion = !reduced_motion; full_bake = 1;
        } else if (key.UnicodeChar == 't' || key.UnicodeChar == 'T') {
            graphics = 0; full_bake = 1;
        } else if (key.UnicodeChar == 'g' || key.UnicodeChar == 'G') {
            if (fb && bg_cache) { graphics = 1; full_bake = 1; }
        } else if (key.UnicodeChar == 'f' || key.UnicodeChar == 'F') {
            reboot_to_firmware();
        } else if (key.UnicodeChar == 'r' || key.UnicodeChar == 'R') {
            RT->ResetSystem(EfiResetCold, EFI_SUCCESS, 0, NULL);
        } else if (key.UnicodeChar == 'p' || key.UnicodeChar == 'P') {
            RT->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
        } else if (key.UnicodeChar == 13) {
            play_launch_transition(g, fb, fw, fh, &f_title, &f_ui, &entries[selected], theme_id, reduced_motion, high_contrast);
            EFI_STATUS lrc = launch_entry(self, &entries[selected]);
            if (!EFI_ERROR(lrc)) return lrc;
            status_banner = "Could not start selected system";
            full_bake = 1;
        }
    }

    if (timer) BS->CloseEvent(timer);
    if (bg_cache) BS->FreePool(bg_cache);
    if (static_buf) BS->FreePool(static_buf);
    if (fb) BS->FreePool(fb);
    if (sel_sprite) BS->FreePool(sel_sprite);
    if (icon_scratch) BS->FreePool(icon_scratch);
    if (font_b36_buf) BS->FreePool(font_b36_buf);
    if (font_b26_buf) BS->FreePool(font_b26_buf);
    if (font_r17_buf) BS->FreePool(font_r17_buf);
    return EFI_SUCCESS;
}
