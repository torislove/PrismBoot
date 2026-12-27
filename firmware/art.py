"""Generate compact PRZ1-compressed 3D liquid-glass assets & anti-aliased Lato font atlases."""
from __future__ import annotations

import math
import struct
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
OUT = HERE / "target"
REPO = HERE.parent

BACKDROP_W, BACKDROP_H = 384, 216
ICON_SIZE = 104

FONT_REG_CANDIDATES = [
    Path("/usr/share/fonts/truetype/lato/Lato-Regular.ttf"),
    Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),
    Path("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"),
]
FONT_BOLD_CANDIDATES = [
    Path("/usr/share/fonts/truetype/lato/Lato-Bold.ttf"),
    Path("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"),
    Path("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"),
]


def _pick_font(candidates: List[Path]) -> Path:
    return next(p for p in candidates if p.is_file())


def packbits_encode(data: bytes) -> bytes:
    """Lossless PackBits-style RLE encoder matching firmware/prism_assets.h (PRZ1)."""
    out = bytearray()
    i = 0
    n = len(data)
    while i < n:
        run_val = data[i]
        run_len = 1
        while i + run_len < n and run_len < 129 and data[i + run_len] == run_val:
            run_len += 1
        if run_len >= 3:
            out.append(257 - run_len)
            out.append(run_val)
            i += run_len
            continue
        lit_start = i
        i += 1
        while i < n and (i - lit_start) < 128:
            if i + 2 < n and data[i] == data[i + 1] == data[i + 2]:
                break
            i += 1
        lit_len = i - lit_start
        out.append(lit_len - 1)
        out.extend(data[lit_start:i])
    return struct.pack("<4sIII", b"PRZ1", len(data), len(out), 0) + bytes(out)


def packbits_decode(blob: bytes) -> bytes:
    magic, raw_size, comp_size, _flags = struct.unpack_from("<4sIII", blob, 0)
    assert magic == b"PRZ1"
    src = memoryview(blob)[16:16 + comp_size]
    out = bytearray()
    si = 0
    while si < len(src) and len(out) < raw_size:
        ctrl = src[si]
        si += 1
        if ctrl < 128:
            count = ctrl + 1
            out.extend(src[si:si + count])
            si += count
        else:
            count = 257 - ctrl
            out.extend(bytes([src[si]]) * count)
            si += 1
    assert len(out) == raw_size
    return bytes(out)


def render_backdrop() -> bytes:
    """Rich layered liquid-aurora backdrop with vibrant optical depth."""
    w, h = 1280, 720
    im = Image.new("RGB", (w, h), "#050918")
    d = ImageDraw.Draw(im)
    orbs = [
        (180, 560, 420, 320, "#3b2e9b"),
        (520, 660, 430, 290, "#9b3d7f"),
        (1090, 140, 460, 310, "#0b6aa8"),
        (820, 420, 360, 240, "#19438f"),
        (160, 120, 300, 220, "#142661"),
    ]
    for cx, cy, rx, ry, col in orbs:
        d.ellipse((cx - rx, cy - ry, cx + rx, cy + ry), fill=col)
    im = im.filter(ImageFilter.GaussianBlur(120))

    # Sweeping luminous prism ribbons
    layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    for i in range(65):
        a = int(135 * math.exp(-i / 20))
        pts = [(x, int(495 - 0.20 * x + 115 * math.sin(x / 235 + i / 210) + i * 1.4)) for x in range(0, w + 8, 8)]
        ld.line(pts, fill=(102, 226, 255, a), width=3)
    for i in range(45):
        a = int(105 * math.exp(-i / 18))
        pts = [(x, int(360 + 0.14 * x + 90 * math.cos(x / 270 - i / 180) + i * 1.3)) for x in range(0, w + 8, 8)]
        ld.line(pts, fill=(178, 120, 255, a), width=2)
    layer = layer.filter(ImageFilter.GaussianBlur(7))
    im = Image.alpha_composite(im.convert("RGBA"), layer).convert("RGB")

    # Subtle sharp specular caustic ridge
    ridge = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    rd = ImageDraw.Draw(ridge)
    pts = [(x, int(495 - 0.20 * x + 115 * math.sin(x / 235))) for x in range(0, w + 8, 8)]
    rd.line(pts, fill=(215, 248, 255, 85), width=2)
    ridge = ridge.filter(ImageFilter.GaussianBlur(2))
    im = Image.alpha_composite(im.convert("RGBA"), ridge).convert("RGB")

    small = im.resize((BACKDROP_W, BACKDROP_H), Image.Resampling.LANCZOS)
    raw = bytearray(small.tobytes("raw", "RGB"))
    # Gentle 4-step quantization improves RLE compression without visible banding
    for idx in range(len(raw)):
        raw[idx] &= 0xFC
    return bytes(raw)


def build_aa_font_blob(font_path: Path, px_size: int) -> bytes:
    """Build a compact proportional 8-bit anti-aliased ASCII 32..126 alpha atlas.

    Binary format ("PAF1"):
      magic[4] = "PAF1"
      u16 line_height
      u16 glyph_count (95: ASCII 32..126)
      95 entries: [i8 x_off, i8 y_off, u8 w, u8 h, u8 advance, u8 pad, u16 offset]
      followed by raw 8-bit alpha bytes for all glyphs.
    """
    font = ImageFont.truetype(str(font_path), px_size)
    ascent, descent = font.getmetrics()
    line_h = ascent + descent

    meta = bytearray()
    pixels = bytearray()
    for code in range(32, 127):
        ch = chr(code)
        adv = max(1, min(255, int(round(font.getlength(ch)))))
        bbox = font.getbbox(ch)
        if not bbox or ch == " ":
            meta.extend(struct.pack("<bbBBBBH", 0, 0, 0, 0, adv, 0, len(pixels)))
            continue
        x0, y0, x1, y1 = bbox
        gw, gh = max(0, x1 - x0), max(0, y1 - y0)
        if gw == 0 or gh == 0:
            meta.extend(struct.pack("<bbBBBBH", 0, 0, 0, 0, adv, 0, len(pixels)))
            continue
        im = Image.new("L", (gw, gh), 0)
        d = ImageDraw.Draw(im)
        d.text((-x0, -y0), ch, fill=255, font=font)
        off = len(pixels)
        if off > 65535:
            raise ValueError("Font atlas exceeds 16-bit offset range")
        # 4-bit-stepped alpha compresses wonderfully and still renders silky smooth!
        raw = bytearray(im.tobytes())
        for k in range(len(raw)):
            raw[k] = (raw[k] & 0xF0) if raw[k] >= 16 else 0
        pixels.extend(raw)
        x_off = max(-127, min(127, x0))
        y_off = max(-127, min(127, y0))
        meta.extend(struct.pack("<bbBBBBH", x_off, y_off, gw, gh, adv, 0, off))

    header = struct.pack("<4sHH", b"PAF1", line_h, 95)
    return header + bytes(meta) + bytes(pixels)


def generate_font_header_fallback(dst: Path) -> None:
    """Keep compact 8x16 header for text-mode/legacy host test compatibility."""
    font_path = _pick_font(FONT_REG_CANDIDATES)
    font = ImageFont.truetype(str(font_path), 14)
    lines = [
        "#ifndef PRISM_FONT_H",
        "#define PRISM_FONT_H",
        "#include <stdint.h>",
        "static const uint8_t prism_font_8x16[95][16] = {",
    ]
    for code in range(32, 127):
        im = Image.new("L", (8, 16), 0)
        ImageDraw.Draw(im).text((4, 8), chr(code), fill=255, font=font, anchor="mm")
        rows = []
        for y in range(16):
            bits = 0
            for x in range(8):
                if im.getpixel((x, y)) >= 110:
                    bits |= 1 << (7 - x)
            rows.append(f"0x{bits:02x}")
        lines.append("    {" + ", ".join(rows) + "},")
    lines.append("};")
    lines.append("#endif /* PRISM_FONT_H */")
    dst.write_text("\n".join(lines) + "\n", encoding="utf-8")


def add_icon_drop_shadow(im: Image.Image) -> Image.Image:
    """Composite subtle 3D drop shadow under icon inside same canvas."""
    w, h = im.size
    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    inner = im.resize((int(w * 0.84), int(h * 0.84)), Image.Resampling.LANCZOS)
    px = (w - inner.width) // 2
    py = int((h - inner.height) * 0.34)
    shadow = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    alpha = inner.split()[3]
    black = Image.new("RGBA", inner.size, (3, 7, 22, 155))
    shadow.paste(black, (px, py + int(h * 0.08)), alpha)
    shadow = shadow.filter(ImageFilter.GaussianBlur(int(h * 0.055)))
    canvas = Image.alpha_composite(canvas, shadow)
    canvas.paste(inner, (px, py), inner)
    return canvas


def build_asset_pack() -> Tuple[Path, Dict[str, int]]:
    OUT.mkdir(parents=True, exist_ok=True)
    backdrop_raw = render_backdrop()
    backdrop_pak = packbits_encode(backdrop_raw)
    assert packbits_decode(backdrop_pak) == backdrop_raw

    # Build smooth anti-aliased Lato font blobs (stored compressed in asset table)
    reg_font = _pick_font(FONT_REG_CANDIDATES)
    bold_font = _pick_font(FONT_BOLD_CANDIDATES)
    entries: List[Tuple[str, bytes]] = [
        ("@font_bold36", packbits_encode(build_aa_font_blob(bold_font, 36))),
        ("@font_bold26", packbits_encode(build_aa_font_blob(bold_font, 26))),
        ("@font_reg17", packbits_encode(build_aa_font_blob(reg_font, 17))),
    ]

    # Collect crisp RGBA icons with built-in soft 3D shadow
    icon_dir = REPO / "theme/icons"
    icon_names = [
        "ubuntu", "windows", "fedora", "debian", "arch", "linuxmint",
        "opensuse", "pop", "manjaro", "nixos", "linux", "recovery",
        "efi", "restart", "shutdown", "help",
    ]
    for name in icon_names:
        p = icon_dir / f"{name}.png"
        if not p.is_file():
            continue
        im = Image.open(p).convert("RGBA").resize((ICON_SIZE, ICON_SIZE), Image.Resampling.LANCZOS)
        im = add_icon_drop_shadow(im)
        r, g, b, a = im.split()
        bgra = Image.merge("RGBA", (b, g, r, a)).tobytes()
        entries.append((name, packbits_encode(bgra)))

    # Binary container: "PRMA", u16 back_w, u16 back_h, u16 icon_sz, u16 entry_count, u32 back_len,
    # then table of [16s name, u32 offset, u32 length], then backdrop_pak + entry blobs.
    header = struct.pack("<4sHHHHI", b"PRMA", BACKDROP_W, BACKDROP_H, ICON_SIZE, len(entries), len(backdrop_pak))
    table_size = len(entries) * 24
    cursor = len(header) + table_size + len(backdrop_pak)
    table = bytearray()
    payload = bytearray(backdrop_pak)
    for name, blob in entries:
        table.extend(struct.pack("<16sII", name.encode("ascii")[:16], cursor, len(blob)))
        payload.extend(blob)
        cursor += len(blob)

    pak_path = OUT / "art.pak"
    pak_path.write_bytes(header + bytes(table) + bytes(payload))
    generate_font_header_fallback(HERE / "prism_font.h")
    stats = {
        "backdrop_raw": len(backdrop_raw),
        "backdrop_pak": len(backdrop_pak),
        "entry_count": len(entries),
        "total_pak": pak_path.stat().st_size,
    }
    return pak_path, stats


if __name__ == "__main__":
    pak, stats = build_asset_pack()
    print(f"Built {pak.name}: {stats['total_pak'] / 1024:.1f} KB total "
          f"(backdrop {stats['backdrop_pak'] / 1024:.1f} KB from {stats['backdrop_raw'] / 1024:.1f} KB raw, "
          f"{stats['entry_count']} entries incl. 3 AA Lato fonts)")
