#include <efi.h>
#include <efilib.h>
#include <stdint.h>
#include "prism_state.h"
#include "prism_conf.h"
#include "prism_assets.h"
#include "prism_glass.h"

extern uint8_t _binary_art_pak_start[];

#define MAX_ENTRIES 16
#define CARDS_PER_PAGE 4
#define OS_IND_BOOT_TO_FW_UI 0x0000000000000001ULL

static EFI_GUID gEfiGlobalVarGuid = EFI_GLOBAL_VARIABLE;
static EFI_GUID gEfiSimpleFsGuid = SIMPLE_FILE_SYSTEM_PROTOCOL;

typedef struct __attribute__((packed)) {
    uint8_t  magic[4];   /* "PRMA" */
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
    {"Ubuntu",     "ubuntu",    "\\EFI\\ubuntu\\shimx64.efi",           PRISM_OS_LINUX,   242, 108,  46},
    {"Ubuntu",     "ubuntu",    "\\EFI\\ubuntu\\grubx64.efi",           PRISM_OS_LINUX,   242, 108,  46},
    {"Windows",    "windows",   "\\EFI\\Microsoft\\Boot\\bootmgfw.efi", PRISM_OS_WINDOWS,  58, 186, 255},
    {"Fedora",     "fedora",    "\\EFI\\fedora\\shimx64.efi",           PRISM_OS_LINUX,    84, 138, 255},
    {"Debian",     "debian",    "\\EFI\\debian\\shimx64.efi",           PRISM_OS_LINUX,   218,  66,  92},
    {"Arch Linux", "arch",      "\\EFI\\arch\\grubx64.efi",             PRISM_OS_LINUX,    48, 182, 240},
    {"Linux Mint", "linuxmint", "\\EFI\\linuxmint\\shimx64.efi",        PRISM_OS_LINUX,   126, 214,  86},
    {"openSUSE",   "opensuse",  "\\EFI\\opensuse\\shimx64.efi",         PRISM_OS_LINUX,   116, 198,  52},
    {"Pop!_OS",    "pop",       "\\EFI\\systemd\\systemd-bootx64.efi",  PRISM_OS_LINUX,    72, 198, 214},
    {"Manjaro",    "manjaro",   "\\EFI\\Manjaro\\grubx64.efi",          PRISM_OS_LINUX,    62, 206, 114},
    {"NixOS",      "nixos",     "\\EFI\\systemd\\systemd-bootx64.efi",  PRISM_OS_LINUX,   116, 148, 238},
    {"rEFInd",     "efi",       "\\EFI\\refind\\refind_x64.efi",        PRISM_OS_OTHER,   100, 196, 255},
};

/* Smooth 24-frame floating sine wave (in pixels) */
static const int8_t kFloatWave[24] = {
    0, -1, -3, -4, -6, -7, -7, -7, -6, -4, -3, -1,
    0,  1,  3,  4,  5,  5,  5,  4,  3,  2,  1,  0,
};

static uint32_t c_strlen(const char *s) {
    uint32_t n = 0; while (s[n]) n++; return n;
}

static void c_strcpy(char *dst, uint32_t cap, const char *src) {
    uint32_t i = 0;
    while (src[i] && i + 1 < cap) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

static void ascii_to_w(const char *src, CHAR16 *dst, uint32_t cap) {
    uint32_t i = 0;
    while (src[i] && i + 1 < cap) { dst[i] = (CHAR16)(unsigned char)src[i]; i++; }
    dst[i] = L'\0';
}

static int file_exists_on_fs(EFI_FILE_PROTOCOL *root, const CHAR16 *path) {
    EFI_FILE_PROTOCOL *f = NULL;
    if (EFI_ERROR(root->Open(root, &f, (CHAR16 *)path, EFI_FILE_MODE_READ, 0))) return 0;
    f->Close(f);
    return 1;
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
    if (EFI_ERROR(rc) || info->FileSize == 0 || info->FileSize > max_bytes) {
        BS->FreePool(info); f->Close(f); return EFI_BAD_BUFFER_SIZE;
    }
    UINTN fsz = (UINTN)info->FileSize;
    BS->FreePool(info);
    rc = BS->AllocatePool(EfiLoaderData, fsz + 1, (VOID **)buf);
    if (EFI_ERROR(rc)) { f->Close(f); return rc; }
    rc = f->Read(f, &fsz, *buf);
    f->Close(f);
    if (EFI_ERROR(rc)) { BS->FreePool(*buf); *buf = NULL; return rc; }
    (*buf)[fsz] = 0;
    *size_out = (uint32_t)fsz;
    return EFI_SUCCESS;
}

static EFI_STATUS write_file_on_fs(EFI_FILE_PROTOCOL *root, const CHAR16 *path, const uint8_t *buf, UINTN len) {
    EFI_FILE_PROTOCOL *f = NULL;
    EFI_STATUS rc = root->Open(root, &f, (CHAR16 *)path,
        EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
    if (EFI_ERROR(rc)) return rc;
    UINTN sz = len;
    rc = f->Write(f, &sz, (VOID *)buf);
    if (!EFI_ERROR(rc)) f->Flush(f);
    f->Close(f);
    return rc;
}

static void add_entry_unique(BootEntry *entries, uint32_t *count, const BootEntry *cand) {
    if (*count >= MAX_ENTRIES) return;
    for (uint32_t i = 0; i < *count; i++) {
        if (entries[i].kind == cand->kind &&
            entries[i].fs_handle == cand->fs_handle &&
            prism_ci_eq(entries[i].loader_ascii, cand->loader_ascii)) {
            return;
        }
    }
    entries[*count] = *cand;
    (*count)++;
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
    if (!prz1_decompress(base + ae->offset, ae->length, buf, raw_size, out_len)) {
        BS->FreePool(buf);
        return NULL;
    }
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
            if (a == 0) continue;
            uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
            prism_blend_pixel(dst, src[0], src[1], src[2], a);
        }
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

static void append_str(char *dst, uint32_t cap, const char *s) {
    uint32_t n = c_strlen(dst);
    uint32_t i = 0;
    while (s[i] && n + 1 < cap) dst[n++] = s[i++];
    dst[n] = '\0';
}

static void append_u32(char *dst, uint32_t cap, uint32_t v) {
    char tmp[16]; int k = 0;
    if (v == 0) tmp[k++] = '0';
    while (v > 0 && k < 15) { tmp[k++] = (char)('0' + (v % 10)); v /= 10; }
    uint32_t n = c_strlen(dst);
    while (k > 0 && n + 1 < cap) dst[n++] = tmp[--k];
    dst[n] = '\0';
}

static void render_scene(
    EFI_GRAPHICS_OUTPUT_PROTOCOL *g,
    const uint8_t *bg_cache,
    uint8_t *fb,
    uint32_t fw, uint32_t fh,
    const PrismAssetHeader *hdr,
    const uint8_t *pak_base,
    uint8_t *icon_scratch,
    const PrismAAFont *f_title,
    const PrismAAFont *f_card,
    const PrismAAFont *f_ui,
    const BootEntry *entries, uint32_t count,
    uint32_t selected, uint32_t default_idx,
    int high_contrast, int reduced_motion, int show_help, int show_about,
    int16_t countdown, int frame_idx,
    const char *status_banner,
    int partial_only
) {
    int any_modal = show_help || show_about;
    int32_t page = (int32_t)(selected / CARDS_PER_PAGE);
    uint32_t start = (uint32_t)page * CARDS_PER_PAGE;
    uint32_t visible = (count > start) ? (count - start) : 0;
    if (visible > CARDS_PER_PAGE) visible = CARDS_PER_PAGE;

    int32_t card_w = (int32_t)(fw / (visible <= 2 ? 4 : (visible == 3 ? 4 : 5)));
    if (card_w < 210) card_w = 210;
    if (card_w > 340) card_w = 340;
    int32_t card_h = card_w + 48;
    int32_t gap = (int32_t)(fw / 34);
    int32_t total_w = (int32_t)visible * card_w + ((int32_t)visible - 1) * gap;
    int32_t start_x = ((int32_t)fw - total_w) / 2;
    int32_t base_y = (int32_t)(fh / 2) - card_h / 2 + 16;

    /* Clear full frame or just the active card strip on animation ticks */
    int32_t dirty_y0 = 0, dirty_h = (int32_t)fh;
    if (partial_only && !any_modal && !high_contrast) {
        dirty_y0 = base_y - 62;
        if (dirty_y0 < 170) dirty_y0 = 170;
        dirty_h = (base_y + card_h + 44) - dirty_y0;
        if (dirty_y0 + dirty_h > (int32_t)fh - 78) dirty_h = (int32_t)fh - 78 - dirty_y0;
        CopyMem(fb + (UINTN)dirty_y0 * fw * 4, (VOID *)(bg_cache + (UINTN)dirty_y0 * fw * 4), (UINTN)dirty_h * fw * 4);
    } else if (high_contrast) {
        for (uint32_t i = 0; i < fw * fh; i++) {
            fb[i * 4 + 0] = 4; fb[i * 4 + 1] = 4; fb[i * 4 + 2] = 6; fb[i * 4 + 3] = 255;
        }
    } else {
        CopyMem(fb, (VOID *)bg_cache, (UINTN)fw * fh * 4);
    }

    if (!partial_only) {
        /* Top brand mark + wordmark (large glowing PrismBoot logo) */
        int32_t bw = prism_aa_width(f_ui, "P R I S M B O O T");
        int32_t bx = ((int32_t)fw - (bw + 42)) / 2;
        prism_draw_logo(fb, fw, fh, bx + 14, 38, 17);
        prism_aa_draw(fb, fw, fh, f_ui, bx + 40, 29, "P R I S M B O O T", 220, 238, 255, 255);

        /* Top live status pill showing key features (ASCII only for clean glyph rendering) */
        char status_pill[128];
        status_pill[0] = '\0';
        append_u32(status_pill, sizeof(status_pill), count);
        append_str(status_pill, sizeof(status_pill), " entries  |  ");
        if (countdown > 0) {
            append_str(status_pill, sizeof(status_pill), "Starting in ");
            append_u32(status_pill, sizeof(status_pill), (uint32_t)countdown);
            append_str(status_pill, sizeof(status_pill), "s");
        } else {
            append_str(status_pill, sizeof(status_pill), "Wait mode");
        }
        append_str(status_pill, sizeof(status_pill), reduced_motion ? "  |  Motion Off" : "  |  3D Glass");
        if (high_contrast) append_str(status_pill, sizeof(status_pill), "  |  High Contrast");

        int32_t spw = prism_aa_width(f_ui, status_pill) + 34;
        prism_draw_pill(fb, fw, fh, ((int32_t)fw - spw) / 2, 70, spw, 30,
                        high_contrast ? 20 : 12, high_contrast ? 20 : 28, high_contrast ? 20 : 58, 175,
                        high_contrast ? 255 : 140, high_contrast ? 255 : 210, high_contrast ? 0 : 255, 165);
        prism_aa_draw(fb, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, status_pill)) / 2, 74,
                      status_pill, 210, 238, 255, 255);

        /* Main headline + simple one-line explanation */
        const char *headline = show_about ? "About PrismBoot & Developer"
                              : show_help ? "All PrismBoot Features & Controls"
                              : (status_banner && status_banner[0]) ? status_banner
                              : "Where would you like to start?";
        prism_aa_draw(fb, fw, fh, f_title,
                      ((int32_t)fw - prism_aa_width(f_title, headline)) / 2, 108,
                      headline, 255, 255, 255, 255);
        if (!any_modal) {
            const char *tip = "Use Arrow keys to pick Windows or Linux, then press Enter.  H: Features  |  A: About & Contribute";
            prism_aa_draw(fb, fw, fh, f_ui,
                          ((int32_t)fw - prism_aa_width(f_ui, tip)) / 2, 148,
                          tip, 192, 222, 252, 225);
        }
    }

    if (show_about) {
        int32_t mw = (int32_t)(fw * 80 / 100);
        if (mw > 1020) mw = 1020;
        int32_t mh = (int32_t)(fh * 62 / 100);
        int32_t mx = ((int32_t)fw - mw) / 2;
        int32_t my = 176;
        prism_draw_liquid_card(fb, bg_cache, fw, fh, mx, my, mw, mh, 28,
                               255, 153, 51, 1, high_contrast, 0, (frame_idx * 38) % 1000);
        const char *dev = "Developer: Kadiyala Manoj   |   Made with love in India   |   scraper.co.in   |   MIT / Apache-2.0";
        prism_aa_draw(fb, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, dev)) / 2, my + 24,
                      dev, 255, 210, 140, 255);

        const char *sec = "PROBLEMS WE SOLVE  ->  PRISMBOOT SOLUTIONS";
        prism_aa_draw(fb, fw, fh, f_ui, mx + 44, my + 60, sec, 145, 232, 255, 255);
        const char *probs[] = {
            "1. Windows updates hide Linux?",
            "2. Menu vanishes too fast?",
            "3. Fear of breaking boot?",
            "4. Hard to read or bad display?",
            "5. Clock drift & Wi-Fi/BT drop?",
            "6. Multi-distro & extra disks?",
        };
        const char *sols[] = {
            "Keeps fallback safe + CRC32 bounded update routing (state.bin)",
            "Wait mode by default -- nothing starts until you press Enter",
            "Auto-backup, dry-run diff, one-click Restore, never deletes OS",
            "3D Glass + High Contrast (C) + Motion toggle (M) + Text (T)",
            "UTC clock check + auto-reconnect after sign-in (OS companion)",
            "Auto-scans all EFI drives + 23 icons + custom prism.conf",
        };
        int32_t rh = (mh - 178) / 6;
        for (int i = 0; i < 6; i++) {
            int32_t ry = my + 92 + i * rh;
            prism_aa_draw(fb, fw, fh, f_ui, mx + 44, ry, probs[i], 255, 198, 130, 255);
            prism_aa_draw(fb, fw, fh, f_ui, mx + 336, ry, sols[i], 232, 244, 255, 255);
        }
        const char *inv1 = "OPEN INVITATION: Help make PrismBoot better! Add distros, icons, translations, or features:";
        const char *inv2 = "github.com/torislove/PrismBoot   |   Support (Razorpay): scraper.co.in/pricing/   |   A / Esc to close";
        prism_aa_draw(fb, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, inv1)) / 2, my + mh - 68,
                      inv1, 150, 245, 185, 255);
        prism_aa_draw(fb, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, inv2)) / 2, my + mh - 40,
                      inv2, 196, 224, 255, 245);
    } else if (show_help) {
        int32_t mw = (int32_t)(fw * 3 / 4);
        if (mw > 940) mw = 940;
        int32_t mh = (int32_t)(fh * 58 / 100);
        int32_t mx = ((int32_t)fw - mw) / 2;
        int32_t my = 186;
        prism_draw_liquid_card(fb, bg_cache, fw, fh, mx, my, mw, mh, 28,
                               96, 200, 255, 1, high_contrast, 0, (frame_idx * 42) % 1000);
        const char *left_col[] = {
            "Arrows / Tab",
            "Enter",
            "H",
            "C",
            "M",
            "T  /  G",
            "F",
            "R  /  P",
            "Esc",
        };
        const char *right_col[] = {
            "Select OS or switch between pages (OS + utilities)",
            "Start selected system (or execute utility action)",
            "Toggle this features & recovery guide",
            "Toggle High Contrast accessibility mode",
            "Toggle 3D Liquid-Glass motion & specular sheen",
            "Switch to safe text fallback / retry graphics",
            "Reboot straight into UEFI Firmware Settings",
            "Restart computer / Power off cleanly",
            "Close help overlay or exit back to firmware",
        };
        int32_t row_h = (mh - 116) / 9;
        for (int i = 0; i < 9; i++) {
            int32_t ry = my + 30 + i * row_h;
            prism_aa_draw(fb, fw, fh, f_ui, mx + 44, ry, left_col[i], 145, 232, 255, 255);
            prism_aa_draw(fb, fw, fh, f_ui, mx + 210, ry, right_col[i], 235, 244, 255, 255);
        }
        const char *sub1 = "Pre-boot: Multi-ESP Auto-Discovery  |  CRC32 Update Routing (state.bin)  |  prism.conf";
        const char *sub2 = "After sign-in (OS companion): Wi-Fi & Bluetooth auto-reconnect  |  UTC clock sync  |  Update watcher";
        prism_aa_draw(fb, fw, fh, f_ui,
                      ((int32_t)fw - prism_aa_width(f_ui, sub1)) / 2, my + mh - 62,
                      sub1, 170, 214, 255, 240);
        prism_aa_draw(fb, fw, fh, f_ui,
                      ((int32_t)fw - prism_aa_width(f_ui, sub2)) / 2, my + mh - 36,
                      sub2, 165, 232, 200, 235);
    } else {
        int32_t sheen_phase = reduced_motion ? 280 : ((frame_idx * 38) % 1000);
        int32_t bob = reduced_motion ? 0 : kFloatWave[frame_idx % 24];

        for (uint32_t i = 0; i < visible; i++) {
            uint32_t idx = start + i;
            int is_sel = (idx == selected);
            int32_t cx = start_x + (int32_t)i * (card_w + gap);
            int32_t cy = base_y + (is_sel ? (-16 + bob) : 8);

            prism_draw_liquid_card(fb, bg_cache, fw, fh, cx, cy, card_w, card_h, 28,
                                   entries[idx].accent_r, entries[idx].accent_g, entries[idx].accent_b,
                                   is_sel, high_contrast, !entries[idx].available, sheen_phase);

            /* Default checkmark badge in top-right corner */
            if (idx == default_idx && entries[idx].available) {
                prism_draw_pill(fb, fw, fh, cx + card_w - 40, cy + 16, 24, 24,
                                56, 210, 255, is_sel ? 210 : 120,
                                210, 250, 255, 220);
                prism_aa_draw(fb, fw, fh, f_ui, cx + card_w - 34, cy + 17, "*", 8, 22, 42, 255);
            }

            /* Crisp anti-aliased icon with soft 3D shadow */
            const PrismAssetEntry *ae = find_asset(hdr, entries[idx].icon);
            if (!ae) ae = find_asset(hdr, "linux");
            if (ae && icon_scratch) {
                uint32_t raw_len = 0;
                uint32_t cap = (uint32_t)hdr->icon_sz * hdr->icon_sz * 4;
                if (prz1_decompress(pak_base + ae->offset, ae->length, icon_scratch, cap, &raw_len)) {
                    uint32_t dst_sz = (uint32_t)(card_w * 54 / 100);
                    if (dst_sz > 128) dst_sz = 128;
                    prism_blend_pixel(fb + ((uint32_t)cy * fw + (uint32_t)cx) * 4, 0, 0, 0, 0);
                    blit_icon_bgra(fb, fw, fh, icon_scratch, hdr->icon_sz,
                                   cx + (card_w - (int32_t)dst_sz) / 2,
                                   cy + 34, dst_sz, !entries[idx].available);
                }
            }

            /* Crisp anti-aliased Lato-Bold OS title */
            const PrismAAFont *lf = (prism_aa_width(f_card, entries[idx].label) > card_w - 24) ? f_ui : f_card;
            int32_t lw = prism_aa_width(lf, entries[idx].label);
            prism_aa_draw(fb, fw, fh, lf,
                          cx + (card_w - lw) / 2,
                          cy + card_h - 102,
                          entries[idx].label,
                          entries[idx].available ? 255 : 175,
                          entries[idx].available ? 255 : 185,
                          entries[idx].available ? 255 : 200,
                          255);

            /* Pill button / state badge */
            if (!entries[idx].available) {
                const char *na = "Unavailable";
                int32_t pw = prism_aa_width(f_ui, na) + 28;
                prism_draw_pill(fb, fw, fh, cx + (card_w - pw) / 2, cy + card_h - 52, pw, 30,
                                90, 56, 20, 175, 255, 190, 96, 220);
                prism_aa_draw(fb, fw, fh, f_ui, cx + (card_w - prism_aa_width(f_ui, na)) / 2,
                              cy + card_h - 48, na, 255, 214, 140, 255);
            } else if (is_sel) {
                const char *cta = (entries[idx].kind == ENTRY_EFI_LOADER) ? "Press Enter" : "Run Action";
                int32_t pw = prism_aa_width(f_ui, cta) + 38;
                prism_draw_pill(fb, fw, fh, cx + (card_w - pw) / 2, cy + card_h - 54, pw, 34,
                                203, 244, 255, 245, 255, 255, 255, 255);
                prism_aa_draw(fb, fw, fh, f_ui, cx + (card_w - prism_aa_width(f_ui, cta)) / 2,
                              cy + card_h - 48, cta, 10, 32, 62, 255);
            } else {
                const char *sub = (entries[idx].kind == ENTRY_EFI_LOADER) ? "Verified EFI" : "System tool";
                prism_aa_draw(fb, fw, fh, f_ui, cx + (card_w - prism_aa_width(f_ui, sub)) / 2,
                              cy + card_h - 46, sub, 178, 202, 232, 205);
            }
        }
    }

    if (!partial_only) {
        /* Page indicator pill */
        if (!any_modal && count > CARDS_PER_PAGE) {
            uint32_t pages = (count + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE;
            char pbuf[96]; pbuf[0] = '\0';
            append_str(pbuf, sizeof(pbuf), "Page ");
            append_u32(pbuf, sizeof(pbuf), (uint32_t)page + 1);
            append_str(pbuf, sizeof(pbuf), " of ");
            append_u32(pbuf, sizeof(pbuf), pages);
            append_str(pbuf, sizeof(pbuf), "  |  Tab to switch  |  Wi-Fi/BT resume after login");
            int32_t pw = prism_aa_width(f_ui, pbuf) + 30;
            int32_t py = base_y + card_h + 46;
            if (py < (int32_t)fh - 94) {
                prism_draw_pill(fb, fw, fh, ((int32_t)fw - pw) / 2, py, pw, 28,
                                12, 26, 56, 160, 140, 200, 255, 140);
                prism_aa_draw(fb, fw, fh, f_ui, ((int32_t)fw - prism_aa_width(f_ui, pbuf)) / 2,
                              py + 4, pbuf, 205, 228, 255, 240);
            }
        }

        /* Bottom interactive feature dock */
        const char *dock[] = {
            "Arrows", "Enter Boot", "Tab Page", "H Help", "A About",
            "C Contrast", "M Motion", "T Text", "F UEFI", "R Reboot", "P Off", "Esc Exit"
        };
        int32_t dock_n = 12;
        int32_t dgap = 8;
        int32_t total_dw = 0;
        for (int i = 0; i < dock_n; i++) total_dw += prism_aa_width(f_ui, dock[i]) + 20;
        total_dw += (dock_n - 1) * dgap;
        int32_t dx = ((int32_t)fw - total_dw) / 2;
        int32_t dy = (int32_t)fh - 72;
        for (int i = 0; i < dock_n; i++) {
            int32_t pw = prism_aa_width(f_ui, dock[i]) + 20;
            if (dx + pw > (int32_t)fw - 12) break;
            prism_draw_pill(fb, fw, fh, dx, dy, pw, 30,
                            high_contrast ? 18 : 14, high_contrast ? 18 : 28, high_contrast ? 18 : 58, 165,
                            high_contrast ? 255 : 130, high_contrast ? 255 : 190, high_contrast ? 0 : 255, 125);
            prism_aa_draw(fb, fw, fh, f_ui, dx + 10, dy + 5, dock[i], 222, 238, 255, 255);
            dx += pw + dgap;
        }
        /* Subtle animated Made in India tricolor shimmer + developer credit */
        const char *credit = "Made with love in India  |  Kadiyala Manoj  |  scraper.co.in  |  MIT / Apache-2.0  |  AS-IS Experimental";
        int32_t cw = prism_aa_width(f_ui, credit);
        int32_t cx = ((int32_t)fw - (cw + 36)) / 2;
        int32_t cy = (int32_t)fh - 31;
        /* Tiny animated saffron / white / green tricolor bar beside credit */
        int32_t fx = cx, fy = cy + 3;
        int32_t wave_s = reduced_motion ? 0 : (kFloatWave[frame_idx % 24] / 4);
        for (int32_t px = 0; px < 24; px++) {
            for (int32_t py = 0; py < 12; py++) {
                int32_t gy = fy + py + ((px > 12) ? wave_s : 0);
                int32_t gx = fx + px;
                if (gy < 0 || gy >= (int32_t)fh || gx < 0 || gx >= (int32_t)fw) continue;
                uint8_t *dst = fb + ((uint32_t)gy * fw + (uint32_t)gx) * 4;
                if (py < 4) { dst[0] = 51; dst[1] = 153; dst[2] = 255; dst[3] = 255; }       /* Saffron #FF9933 */
                else if (py < 8) { dst[0] = 255; dst[1] = 255; dst[2] = 255; dst[3] = 255; } /* White */
                else { dst[0] = 8; dst[1] = 136; dst[2] = 19; dst[3] = 255; }                /* India Green #138808 */
            }
        }
        /* Tiny navy Ashoka Chakra center dot */
        if (fy + 5 >= 0 && fy + 6 < (int32_t)fh) {
            for (int32_t px = 11; px <= 13; px++) {
                uint8_t *dst = fb + ((uint32_t)(fy + 5) * fw + (uint32_t)(fx + px)) * 4;
                dst[0] = 128; dst[1] = 0; dst[2] = 0; dst[3] = 255;
            }
        }
        prism_aa_draw(fb, fw, fh, f_ui, cx + 32, cy, credit, 196, 218, 244, 225);
    }

    g->Blt(g, (EFI_GRAPHICS_OUTPUT_BLT_PIXEL *)(fb + (UINTN)dirty_y0 * fw * 4),
           EfiBltBufferToVideo, 0, 0, 0, (UINTN)dirty_y0, fw, (UINTN)dirty_h, fw * 4);
}

EFI_STATUS efi_main(EFI_HANDLE self, EFI_SYSTEM_TABLE *st) {
    InitializeLib(self, st);
    EFI_LOADED_IMAGE *me = NULL;
    BS->HandleProtocol(self, &LoadedImageProtocol, (VOID **)&me);

    PrismConf conf;
    prism_conf_defaults(&conf);
    PrismState update_state;
    int has_state = 0;
    EFI_FILE_PROTOCOL *self_root = NULL;

    if (me && me->DeviceHandle) {
        EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *self_fs = NULL;
        if (!EFI_ERROR(BS->HandleProtocol(me->DeviceHandle, &gEfiSimpleFsGuid, (VOID **)&self_fs)) &&
            !EFI_ERROR(self_fs->OpenVolume(self_fs, &self_root))) {
            uint8_t *cbuf = NULL; uint32_t clen = 0;
            if (!EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\prism.conf", &cbuf, &clen, 16384))) {
                prism_conf_parse((const char *)cbuf, clen, &conf);
                BS->FreePool(cbuf);
            }
            uint8_t *sbuf = NULL; uint32_t slen = 0;
            if (!EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\state.bin", &sbuf, &slen, 512)) &&
                slen == PRISM_STATE_SIZE) {
                CopyMem(&update_state, sbuf, PRISM_STATE_SIZE);
                has_state = prism_state_validate(&update_state);
                BS->FreePool(sbuf);
            }
            if (!has_state &&
                !EFI_ERROR(read_file_on_fs(self_root, L"\\EFI\\PrismBoot\\state.bak", &sbuf, &slen, 512)) &&
                slen == PRISM_STATE_SIZE) {
                CopyMem(&update_state, sbuf, PRISM_STATE_SIZE);
                has_state = prism_state_validate(&update_state);
                BS->FreePool(sbuf);
            }
        }
    }

    BootEntry entries[MAX_ENTRIES];
    uint32_t entry_count = 0;

    for (uint8_t c = 0; c < conf.entry_count; c++) {
        if (conf.entries[c].hidden && !conf.show_hidden) continue;
        BootEntry be; ZeroMem(&be, sizeof(be));
        c_strcpy(be.label, sizeof(be.label), conf.entries[c].label);
        c_strcpy(be.icon, sizeof(be.icon), conf.entries[c].icon);
        c_strcpy(be.loader_ascii, sizeof(be.loader_ascii), conf.entries[c].loader);
        ascii_to_w(be.loader_ascii, be.loader_w, 64);
        be.os_kind = prism_ci_eq(be.icon, "windows") ? PRISM_OS_WINDOWS : PRISM_OS_LINUX;
        be.accent_r = 90; be.accent_g = 190; be.accent_b = 255;
        be.kind = ENTRY_EFI_LOADER;
        be.available = 0;
        add_entry_unique(entries, &entry_count, &be);
    }

    UINTN handle_count = 0;
    EFI_HANDLE *handles = NULL;
    if (conf.auto_detect &&
        !EFI_ERROR(BS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFsGuid, NULL, &handle_count, &handles))) {
        for (UINTN h = 0; h < handle_count; h++) {
            EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *fs = NULL;
            EFI_FILE_PROTOCOL *vol = NULL;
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
                    be.fs_handle = handles[h];
                    be.os_kind = kKnownLoaders[k].os_kind;
                    be.accent_r = kKnownLoaders[k].r;
                    be.accent_g = kKnownLoaders[k].g;
                    be.accent_b = kKnownLoaders[k].b;
                    be.kind = ENTRY_EFI_LOADER;
                    be.available = 1;
                    add_entry_unique(entries, &entry_count, &be);
                }
            }
            vol->Close(vol);
        }
        BS->FreePool(handles);
    }

    /* Utility actions on page 2 (or inline if fewer OSes) */
    {
        BootEntry fw_e; ZeroMem(&fw_e, sizeof(fw_e));
        c_strcpy(fw_e.label, sizeof(fw_e.label), "UEFI Setup");
        c_strcpy(fw_e.icon, sizeof(fw_e.icon), "efi");
        fw_e.accent_r = 56; fw_e.accent_g = 189; fw_e.accent_b = 248;
        fw_e.kind = ENTRY_UEFI_SETUP; fw_e.available = 1;
        add_entry_unique(entries, &entry_count, &fw_e);

        BootEntry rb_e; ZeroMem(&rb_e, sizeof(rb_e));
        c_strcpy(rb_e.label, sizeof(rb_e.label), "Restart");
        c_strcpy(rb_e.icon, sizeof(rb_e.icon), "restart");
        rb_e.accent_r = 34; rb_e.accent_g = 197; rb_e.accent_b = 94;
        rb_e.kind = ENTRY_REBOOT; rb_e.available = 1;
        add_entry_unique(entries, &entry_count, &rb_e);

        BootEntry po_e; ZeroMem(&po_e, sizeof(po_e));
        c_strcpy(po_e.label, sizeof(po_e.label), "Power off");
        c_strcpy(po_e.icon, sizeof(po_e.icon), "shutdown");
        po_e.accent_r = 239; po_e.accent_g = 68; po_e.accent_b = 68;
        po_e.kind = ENTRY_POWEROFF; po_e.available = 1;
        add_entry_unique(entries, &entry_count, &po_e);
    }

    const char *status_banner = NULL;
    if (has_state && prism_state_is_active(&update_state)) {
        for (uint32_t i = 0; i < entry_count; i++) {
            if (entries[i].available && prism_ci_eq(entries[i].loader_ascii, update_state.loader_path)) {
                EFI_INPUT_KEY k;
                if (!EFI_ERROR(st->ConIn->ReadKeyStroke(st->ConIn, &k))) {
                    status_banner = "Update auto-boot paused by keypress";
                    break;
                }
                if (prism_state_step(&update_state) && self_root) {
                    write_file_on_fs(self_root, L"\\EFI\\PrismBoot\\state.bin",
                                     (const uint8_t *)&update_state, PRISM_STATE_SIZE);
                    EFI_STATUS lrc = launch_entry(self, &entries[i]);
                    if (!EFI_ERROR(lrc)) return lrc;
                    status_banner = "Update loader failed — choose manually";
                }
                break;
            }
        }
        if (!status_banner) status_banner = "Update status unknown — review options";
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
    uint8_t *bg_cache = NULL, *fb = NULL, *icon_scratch = NULL;
    uint8_t *font_b36_buf = NULL, *font_b26_buf = NULL, *font_r17_buf = NULL;
    PrismAAFont f_title, f_card, f_ui;
    ZeroMem(&f_title, sizeof(f_title));
    ZeroMem(&f_card, sizeof(f_card));
    ZeroMem(&f_ui, sizeof(f_ui));
    int graphics = 0;
    int high_contrast = conf.high_contrast;
    int reduced_motion = conf.reduced_motion;
    int show_help = 0;
    int show_about = 0;
    int16_t countdown = conf.timeout;
    const PrismAssetHeader *hdr = (const PrismAssetHeader *)_binary_art_pak_start;

    if (!conf.text_mode &&
        !EFI_ERROR(BS->LocateProtocol(&GraphicsOutputProtocol, NULL, (VOID **)&g)) &&
        g && g->Mode && g->Mode->Info &&
        hdr->magic[0] == 'P' && hdr->magic[1] == 'R' && hdr->magic[2] == 'M' && hdr->magic[3] == 'A') {
        fw = g->Mode->Info->HorizontalResolution;
        fh = g->Mode->Info->VerticalResolution;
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
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, fb_bytes, (VOID **)&fb)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, bg_raw_cap, (VOID **)&bg_raw)) &&
                !EFI_ERROR(BS->AllocatePool(EfiLoaderData, (UINTN)hdr->icon_sz * hdr->icon_sz * 4, (VOID **)&icon_scratch))) {
                uint32_t out_len = 0;
                const uint8_t *bg_pak = _binary_art_pak_start + sizeof(PrismAssetHeader) + hdr->entry_count * sizeof(PrismAssetEntry);
                if (prz1_decompress(bg_pak, hdr->back_len, bg_raw, bg_raw_cap, &out_len)) {
                    prism_render_backdrop_rgb(bg_raw, hdr->back_w, hdr->back_h, bg_cache, fw, fh);
                    graphics = 1;
                }
            }
            if (bg_raw) BS->FreePool(bg_raw);
        }
    }

    /* Event-driven 12 FPS animation timer (75 ms) with dirty-rect blitting */
    EFI_EVENT timer = NULL;
    BS->CreateEvent(EVT_TIMER, TPL_APPLICATION, NULL, NULL, &timer);
    BS->SetTimer(timer, TimerPeriodic, 750000ULL); /* 75 ms */

    int full_redraw = 1, anim_redraw = 0, frame_idx = 0, tick_div = 0;
    for (;;) {
        if (full_redraw || anim_redraw) {
            if (graphics && fb && bg_cache) {
                render_scene(g, bg_cache, fb, fw, fh, hdr, _binary_art_pak_start, icon_scratch,
                             &f_title, &f_card, &f_ui,
                             entries, entry_count, selected, default_idx,
                             high_contrast, reduced_motion, show_help, show_about,
                             countdown, frame_idx, status_banner,
                             !full_redraw && anim_redraw);
            } else {
                st->ConOut->ClearScreen(st->ConOut);
                Print(L"PRISMBOOT\r\n");
                if (status_banner) Print(L"%a\r\n", status_banner);
                Print(L"\r\n");
                for (uint32_t i = 0; i < entry_count; i++) {
                    Print(L" %s %a%s\r\n", (i == selected) ? L">" : L" ",
                          entries[i].label, entries[i].available ? L"" : L" (Unavailable)");
                }
                Print(L"\r\nArrows: choose  Enter: start  F: UEFI  R: reboot  P: off  Esc: exit\r\n");
            }
            full_redraw = 0;
            anim_redraw = 0;
        }

        EFI_EVENT wait_list[2] = {st->ConIn->WaitForKey, timer};
        UINTN idx = 0;
        BS->WaitForEvent(2, wait_list, &idx);

        if (idx == 1) {
            tick_div++;
            if (tick_div >= 13) { /* ~1 s */
                tick_div = 0;
                if (countdown > 0 && !show_help && !show_about) {
                    countdown--;
                    full_redraw = 1;
                    if (countdown == 0) {
                        EFI_STATUS lrc = launch_entry(self, &entries[selected]);
                        if (!EFI_ERROR(lrc)) return lrc;
                        status_banner = "Could not start selected system";
                        countdown = -1;
                    }
                }
            }
            if (graphics && !reduced_motion && !high_contrast && !show_help && !show_about) {
                frame_idx++;
                anim_redraw = 1;
            }
            continue;
        }

        EFI_INPUT_KEY key;
        if (EFI_ERROR(st->ConIn->ReadKeyStroke(st->ConIn, &key))) continue;
        if (countdown > 0) { countdown = -1; full_redraw = 1; }

        if (key.UnicodeChar == 'h' || key.UnicodeChar == 'H') { show_help = !show_help; show_about = 0; full_redraw = 1; continue; }
        if (key.UnicodeChar == 'a' || key.UnicodeChar == 'A') { show_about = !show_about; show_help = 0; full_redraw = 1; continue; }
        if (show_help || show_about) {
            if (key.ScanCode == SCAN_ESC) { show_help = 0; show_about = 0; full_redraw = 1; }
            continue;
        }
        if (key.ScanCode == SCAN_ESC) { st->ConOut->ClearScreen(st->ConOut); break; }
        if (key.ScanCode == SCAN_LEFT || key.ScanCode == SCAN_UP) {
            selected = (selected + entry_count - 1) % entry_count; full_redraw = 1;
        } else if (key.ScanCode == SCAN_RIGHT || key.ScanCode == SCAN_DOWN) {
            selected = (selected + 1) % entry_count; full_redraw = 1;
        } else if (key.UnicodeChar == 9 || key.ScanCode == SCAN_PAGE_DOWN) {
            uint32_t pages = (entry_count + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE;
            uint32_t next_page = ((selected / CARDS_PER_PAGE) + 1) % pages;
            selected = next_page * CARDS_PER_PAGE; full_redraw = 1;
        } else if (key.ScanCode == SCAN_PAGE_UP) {
            uint32_t pages = (entry_count + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE;
            uint32_t prev_page = ((selected / CARDS_PER_PAGE) + pages - 1) % pages;
            selected = prev_page * CARDS_PER_PAGE; full_redraw = 1;
        } else if (key.UnicodeChar == 'c' || key.UnicodeChar == 'C') {
            high_contrast = !high_contrast; full_redraw = 1;
        } else if (key.UnicodeChar == 'm' || key.UnicodeChar == 'M') {
            reduced_motion = !reduced_motion; full_redraw = 1;
        } else if (key.UnicodeChar == 't' || key.UnicodeChar == 'T') {
            graphics = 0; full_redraw = 1;
        } else if (key.UnicodeChar == 'g' || key.UnicodeChar == 'G') {
            if (fb && bg_cache) { graphics = 1; full_redraw = 1; }
        } else if (key.UnicodeChar == 'f' || key.UnicodeChar == 'F') {
            reboot_to_firmware();
        } else if (key.UnicodeChar == 'r' || key.UnicodeChar == 'R') {
            RT->ResetSystem(EfiResetCold, EFI_SUCCESS, 0, NULL);
        } else if (key.UnicodeChar == 'p' || key.UnicodeChar == 'P') {
            RT->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
        } else if (key.UnicodeChar == 13) {
            EFI_STATUS lrc = launch_entry(self, &entries[selected]);
            if (!EFI_ERROR(lrc)) return lrc;
            status_banner = "Could not start selected system";
            full_redraw = 1;
        }
    }

    if (timer) BS->CloseEvent(timer);
    if (bg_cache) BS->FreePool(bg_cache);
    if (fb) BS->FreePool(fb);
    if (icon_scratch) BS->FreePool(icon_scratch);
    if (font_b36_buf) BS->FreePool(font_b36_buf);
    if (font_b26_buf) BS->FreePool(font_b26_buf);
    if (font_r17_buf) BS->FreePool(font_r17_buf);
    return EFI_SUCCESS;
}
