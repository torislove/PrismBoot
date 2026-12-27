#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/prism_state.h"
#include "../firmware/prism_conf.h"
#include "../firmware/prism_assets.h"

static uint8_t *read_all(const char *path, uint32_t *out_len) {
    FILE *f = fopen(path, "rb");
    assert(f != NULL);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    assert(sz > 0);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    assert(buf != NULL);
    assert(fread(buf, 1, (size_t)sz, f) == (size_t)sz);
    fclose(f);
    *out_len = (uint32_t)sz;
    return buf;
}

int main(int argc, char **argv) {
    assert(argc == 3);

    /* 1. Verify Python-encoded state.bin matches C struct & CRC32 byte-for-byte */
    uint32_t slen = 0;
    uint8_t *sraw = read_all(argv[1], &slen);
    assert(slen == PRISM_STATE_SIZE);
    PrismState st;
    memcpy(&st, sraw, PRISM_STATE_SIZE);
    free(sraw);

    assert(prism_state_validate(&st) == 1);
    assert(prism_state_is_active(&st) == 1);
    assert(st.os_kind == PRISM_OS_WINDOWS);
    assert(st.attempts_left == 3);
    assert(prism_state_step(&st) == 1 && st.attempts_left == 2);
    assert(prism_state_step(&st) == 1 && st.attempts_left == 1);
    assert(prism_state_step(&st) == 1 && st.attempts_left == 0);
    assert(prism_state_is_active(&st) == 0);
    assert(prism_state_step(&st) == 0);
    /* Corrupt CRC must fail */
    st.loader_path[2] ^= 1;
    assert(prism_state_validate(&st) == 0);

    /* 2. Verify prism_conf.h parser */
    const char *conf_src =
        "# header\n"
        "timeout = 12\n"
        "default = Fedora\n"
        "high_contrast = true\n"
        "[entry]\n"
        "label = Arch Linux\n"
        "loader = /EFI/arch/grubx64.efi\n"
        "icon = arch\n"
        "[entry]\n"
        "label = Unsafe\n"
        "loader = /EFI/../bad.efi\n";
    PrismConf cfg;
    prism_conf_parse(conf_src, (uint32_t)strlen(conf_src), &cfg);
    assert(cfg.timeout == 12);
    assert(strcmp(cfg.default_entry, "Fedora") == 0);
    assert(cfg.high_contrast == 1);
    assert(cfg.entry_count == 1);
    assert(strcmp(cfg.entries[0].loader, "\\EFI\\arch\\grubx64.efi") == 0);

    /* 3. Verify PRZ1 decompression on real firmware/target/art.pak + rendering */
    uint32_t plen = 0;
    uint8_t *pak = read_all(argv[2], &plen);
    assert(plen > 16 && plen < 2 * 1024 * 1024);
    assert(pak[0] == 'P' && pak[1] == 'R' && pak[2] == 'M' && pak[3] == 'A');
    uint16_t bw = (uint16_t)(pak[4] | (pak[5] << 8));
    uint16_t bh = (uint16_t)(pak[6] | (pak[7] << 8));
    uint16_t isz = (uint16_t)(pak[8] | (pak[9] << 8));
    uint16_t icnt = (uint16_t)(pak[10] | (pak[11] << 8));
    uint32_t blen = prz1_u32(pak + 12);
    assert(bw == 384 && bh == 216 && isz == 160 && icnt >= 15);

    uint32_t bg_cap = (uint32_t)bw * bh * 3;
    uint8_t *bg_rgb = (uint8_t *)malloc(bg_cap);
    uint32_t out_len = 0;
    const uint8_t *bg_pak = pak + 16 + icnt * 24;
    assert(prz1_decompress(bg_pak, blen, bg_rgb, bg_cap, &out_len) == 1);
    assert(out_len == bg_cap);

    uint8_t *fb = (uint8_t *)malloc(800 * 600 * 4);
    prism_render_backdrop_rgb(bg_rgb, bw, bh, fb, 800, 600);
    prism_draw_glass_card(fb, 800, 600, 120, 150, 240, 260, 24, 1, 0, 0);
    prism_draw_glass_card(fb, 800, 600, 440, 150, 240, 260, 24, 0, 1, 0);
    free(fb);
    free(bg_rgb);

    /* Decompress every entry (icons + anti-aliased Lato font atlases) */
    uint32_t icap = (uint32_t)isz * isz * 4;
    for (uint16_t i = 0; i < icnt; i++) {
        const uint8_t *ent = pak + 16 + i * 24;
        uint32_t off = prz1_u32(ent + 16);
        uint32_t len = prz1_u32(ent + 20);
        uint32_t raw_sz = prz1_u32(pak + off + 4);
        uint8_t *ebuf = (uint8_t *)malloc(raw_sz);
        assert(ebuf != NULL);
        uint32_t dec = 0;
        assert(prz1_decompress(pak + off, len, ebuf, raw_sz, &dec) == 1);
        assert(dec == raw_sz);
        if (ent[0] != '@') assert(dec == icap);
        free(ebuf);
    }
    free(pak);

    printf("C firmware core tests passed (state CRC32, conf parser, %u icons + backdrop decoded)\n", icnt);
    return 0;
}
