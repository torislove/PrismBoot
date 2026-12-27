"""Generate PrismBoot's GRUB theme assets: bundled .pf2 fonts, icon pack, and theme presets."""
from __future__ import annotations

import json
import math
import shutil
import subprocess
from pathlib import Path
from typing import Dict, List, Tuple

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent
ICONS = ROOT / "icons"
FONTS = ROOT / "fonts"
PRESETS = ROOT / "presets"

FONT_CANDIDATES = [
    Path("/usr/share/fonts/truetype/lato/Lato-Regular.ttf"),
    Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),
    Path("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf"),
]
BOLD_FONT_CANDIDATES = [
    Path("/usr/share/fonts/truetype/lato/Lato-Bold.ttf"),
    Path("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"),
    Path("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf"),
]

# Original Apache-2.0 geometric badges (zero third-party bitmap assets).
DISTRO_SPECS: Dict[str, Tuple[str, str, str]] = {
    "ubuntu": ("#e95420", "#ffffff", "ring"),
    "debian": ("#a81d33", "#ffffff", "swirl"),
    "fedora": ("#3c6eb4", "#ffffff", "f"),
    "arch": ("#1793d1", "#ffffff", "peak"),
    "linuxmint": ("#87cf3e", "#0e2210", "leaf"),
    "opensuse": ("#73ba25", "#ffffff", "eye"),
    "pop": ("#48b9c7", "#0b1a24", "p"),
    "manjaro": ("#35bf5c", "#0b1f14", "m"),
    "nixos": ("#5277c3", "#ffffff", "hex"),
    "kali": ("#2677e3", "#ffffff", "k"),
    "elementary": ("#64baff", "#081b2f", "e"),
    "rocky": ("#10b981", "#071f17", "mount"),
    "almalinux": ("#ff4649", "#ffffff", "star"),
    "gentoo": ("#54487a", "#e6e0ff", "g"),
    "windows": ("#2aa4f4", "#ffffff", "grid"),
    "linux": ("#64748b", "#f8fafc", "term"),
    "recovery": ("#f59e0b", "#1c1303", "shield"),
    "snapshot": ("#8b5cf6", "#ffffff", "clock"),
    "memtest": ("#06b6d4", "#042228", "chip"),
    "efi": ("#38bdf8", "#071b2d", "gear"),
    "restart": ("#22c55e", "#052010", "reboot"),
    "shutdown": ("#ef4444", "#ffffff", "power"),
    "help": ("#60a5fa", "#061931", "question"),
}


def find_font(candidates: List[Path]) -> Path:
    for p in candidates:
        if p.is_file():
            return p
    raise FileNotFoundError(f"No suitable TrueType font found among {candidates}")


def draw_icon(name: str, bg: str, fg: str, glyph: str, size: int = 128) -> Image.Image:
    scale = 4
    s = size * scale
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    pad = int(s * 0.08)
    r = int(s * 0.24)
    d.rounded_rectangle((pad, pad, s - pad, s - pad), r, fill=bg)
    # Subtle glass specular arc on top edge
    d.rounded_rectangle((pad, pad, s - pad, s - pad), r, outline=(255, 255, 255, 95), width=scale * 2)

    cx, cy = s // 2, s // 2
    w = int(s * 0.065)

    if glyph == "ring":
        rad = int(s * 0.21)
        d.ellipse((cx - rad, cy - rad, cx + rad, cy + rad), outline=fg, width=w)
        for deg in (180, 60, -60):
            a, b = math.cos(math.radians(deg)), math.sin(math.radians(deg))
            px, py = cx + a * rad, cy + b * rad
            nr = int(s * 0.065)
            d.ellipse((px - nr - scale * 2, py - nr - scale * 2, px + nr + scale * 2, py + nr + scale * 2), fill=bg)
            d.ellipse((px - nr, py - nr, px + nr, py + nr), fill=fg)
    elif glyph == "grid":
        g = int(s * 0.16)
        gap = int(s * 0.04)
        for ix in (-1, 0):
            for iy in (-1, 0):
                x0 = cx + gap // 2 if ix == 0 else cx - gap // 2 - g
                y0 = cy + gap // 2 if iy == 0 else cy - gap // 2 - g
                d.rounded_rectangle((x0, y0, x0 + g, y0 + g), scale * 2, fill=fg)
    elif glyph == "peak":
        d.polygon([(cx, int(s * 0.24)), (int(s * 0.74), int(s * 0.74)), (int(s * 0.26), int(s * 0.74))], fill=fg)
        d.polygon([(cx, int(s * 0.50)), (int(s * 0.58), int(s * 0.74)), (int(s * 0.42), int(s * 0.74))], fill=bg)
    elif glyph == "swirl":
        rad = int(s * 0.22)
        d.arc((cx - rad, cy - rad, cx + rad, cy + rad), 20, 320, fill=fg, width=w)
        r2 = int(s * 0.12)
        d.arc((cx - r2, cy - r2, cx + r2, cy + r2), 80, 350, fill=fg, width=int(w * 0.75))
    elif glyph == "hex":
        pts = [(cx + math.cos(math.radians(60 * i - 30)) * s * 0.23, cy + math.sin(math.radians(60 * i - 30)) * s * 0.23) for i in range(6)]
        d.polygon(pts, outline=fg, width=w)
    elif glyph == "shield":
        pts = [(cx, int(s * 0.23)), (int(s * 0.73), int(s * 0.34)), (int(s * 0.68), int(s * 0.62)), (cx, int(s * 0.77)), (int(s * 0.32), int(s * 0.62)), (int(s * 0.27), int(s * 0.34))]
        d.polygon(pts, outline=fg, width=w)
        d.line([(cx, int(s * 0.38)), (cx, int(s * 0.62))], fill=fg, width=w)
        d.line([(int(s * 0.39), cy), (int(s * 0.61), cy)], fill=fg, width=w)
    elif glyph == "clock":
        rad = int(s * 0.22)
        d.ellipse((cx - rad, cy - rad, cx + rad, cy + rad), outline=fg, width=w)
        d.line([(cx, cy), (cx, cy - int(s * 0.13))], fill=fg, width=int(w * 0.85))
        d.line([(cx, cy), (cx + int(s * 0.10), cy + int(s * 0.06))], fill=fg, width=int(w * 0.85))
    elif glyph == "chip":
        b = int(s * 0.18)
        d.rounded_rectangle((cx - b, cy - b, cx + b, cy + b), scale * 4, outline=fg, width=w)
        for off in (-0.10, 0.0, 0.10):
            p = int(s * off)
            d.line([(cx + p, cy - b - int(s * 0.07)), (cx + p, cy - b)], fill=fg, width=scale * 3)
            d.line([(cx + p, cy + b), (cx + p, cy + b + int(s * 0.07))], fill=fg, width=scale * 3)
            d.line([(cx - b - int(s * 0.07), cy + p), (cx - b, cy + p)], fill=fg, width=scale * 3)
            d.line([(cx + b, cy + p), (cx + b + int(s * 0.07), cy + p)], fill=fg, width=scale * 3)
    elif glyph == "gear":
        rad = int(s * 0.19)
        for i in range(8):
            a = math.radians(i * 45)
            x1, y1 = cx + math.cos(a) * s * 0.25, cy + math.sin(a) * s * 0.25
            d.ellipse((x1 - s * 0.055, y1 - s * 0.055, x1 + s * 0.055, y1 + s * 0.055), fill=fg)
        d.ellipse((cx - rad, cy - rad, cx + rad, cy + rad), fill=fg)
        ir = int(s * 0.095)
        d.ellipse((cx - ir, cy - ir, cx + ir, cy + ir), fill=bg)
    elif glyph == "reboot":
        rad = int(s * 0.21)
        d.arc((cx - rad, cy - rad, cx + rad, cy + rad), 40, 320, fill=fg, width=w)
        d.polygon([(cx + int(s * 0.17), cy - int(s * 0.22)), (cx + int(s * 0.26), cy - int(s * 0.08)), (cx + int(s * 0.09), cy - int(s * 0.08))], fill=fg)
    elif glyph == "power":
        rad = int(s * 0.20)
        d.arc((cx - rad, cy - rad, cx + rad, cy + rad), 305, 235, fill=fg, width=w)
        d.line([(cx, int(s * 0.25)), (cx, cy)], fill=fg, width=w)
    elif glyph == "m":
        d.rectangle((int(s * 0.27), int(s * 0.27), int(s * 0.42), int(s * 0.73)), fill=fg)
        d.rectangle((int(s * 0.27), int(s * 0.27), int(s * 0.56), int(s * 0.42)), fill=fg)
        d.rectangle((int(s * 0.46), int(s * 0.46), int(s * 0.56), int(s * 0.73)), fill=fg)
        d.rectangle((int(s * 0.60), int(s * 0.27), int(s * 0.73), int(s * 0.73)), fill=fg)
    elif glyph == "term":
        d.line([(int(s * 0.30), int(s * 0.38)), (int(s * 0.46), cy), (int(s * 0.30), int(s * 0.62))], fill=fg, width=w)
        d.line([(int(s * 0.52), int(s * 0.62)), (int(s * 0.70), int(s * 0.62))], fill=fg, width=w)
    elif glyph == "eye":
        rad = int(s * 0.22)
        d.ellipse((cx - rad, cy - rad, cx + rad, cy + rad), outline=fg, width=w)
        d.ellipse((cx - int(s * 0.07), cy - int(s * 0.07), cx + int(s * 0.07), cy + int(s * 0.07)), fill=fg)
    elif glyph == "leaf":
        d.rounded_rectangle((int(s * 0.26), int(s * 0.30), int(s * 0.74), int(s * 0.70)), int(s * 0.14), outline=fg, width=w)
        d.line([(int(s * 0.36), int(s * 0.60)), (int(s * 0.60), int(s * 0.40))], fill=fg, width=int(w * 0.8))
    elif glyph == "mount":
        d.polygon([(int(s * 0.24), int(s * 0.68)), (int(s * 0.46), int(s * 0.32)), (int(s * 0.60), int(s * 0.52)), (int(s * 0.70), int(s * 0.40)), (int(s * 0.78), int(s * 0.68))], outline=fg, width=int(w * 0.85))
    elif glyph == "star":
        pts = []
        for i in range(10):
            r_cur = s * (0.24 if i % 2 == 0 else 0.11)
            a = math.radians(i * 36 - 90)
            pts.append((cx + math.cos(a) * r_cur, cy + math.sin(a) * r_cur))
        d.polygon(pts, fill=fg)
    else:
        from PIL import ImageFont
        font_path = find_font(BOLD_FONT_CANDIDATES)
        label_map = {"f": "f", "p": "P!", "k": "K", "e": "e", "g": "G", "question": "?"}
        ch = label_map.get(glyph, name[0].upper())
        font = ImageFont.truetype(str(font_path), int(s * (0.42 if len(ch) == 1 else 0.30)))
        d.text((cx, cy), ch, fill=fg, font=font, anchor="mm")

    return im.resize((size, size), Image.Resampling.LANCZOS)


def generate_fonts() -> List[str]:
    FONTS.mkdir(parents=True, exist_ok=True)
    mkfont = shutil.which("grub-mkfont")
    if not mkfont:
        return []
    reg = find_font(FONT_CANDIDATES)
    bold = find_font(BOLD_FONT_CANDIDATES)
    generated = []
    for size in (16, 20, 24, 28, 36):
        out = FONTS / f"prism-{size}.pf2"
        subprocess.run(
            [mkfont, "-s", str(size), "-n", f"Prism Regular {size}", "-o", str(out), str(reg)],
            check=True,
        )
        generated.append(out.name)
    out_bold = FONTS / "prism-bold-28.pf2"
    subprocess.run(
        [mkfont, "-s", "28", "-n", "Prism Bold 28", "-o", str(out_bold), str(bold)],
        check=True,
    )
    generated.append(out_bold.name)
    return generated


def write_theme_presets() -> None:
    def render_theme(title: str, bg: str, item_font: str, item_color: str, sel_color: str, icon_sz: int, item_h: int, width: str, left: str) -> str:
        return f"""title-text: "{title}"
desktop-image: "sky.png"
desktop-color: "{bg}"
terminal-font: "Prism Regular 16"
title-font: "Prism Bold 28"
title-color: "#e8f4ff"

+ label {{
  top = 10%
  left = 20%
  width = 60%
  height = 5%
  align = "center"
  font = "Prism Bold 28"
  color = "#e8f4ff"
  text = "PRISMBOOT  ·  Choose your operating system"
}}

+ boot_menu {{
  left = {left}
  top = 24%
  width = {width}
  height = 52%
  item_font = "{item_font}"
  item_color = "{item_color}"
  selected_item_color = "{sel_color}"
  icon_width = {icon_sz}
  icon_height = {icon_sz}
  item_icon_space = 22
  item_height = {item_h}
  item_padding = 10
  item_spacing = 10
  item_pixmap_style = "rest_*.png"
  selected_item_pixmap_style = "focus_*.png"
}}

+ label {{
  id = "__timeout__"
  left = 20%
  top = 80%
  width = 60%
  height = 5%
  align = "center"
  font = "Prism Regular 24"
  color = "#bdeaff"
  text = "Starting selected system in %d s  (press any arrow to pause)"
}}

+ label {{
  left = 15%
  top = 88%
  width = 70%
  height = 4%
  align = "center"
  font = "Prism Regular 16"
  color = "#9bb6d6"
  text = "Arrows: select    Enter: boot    E: edit    C: command line"
}}
"""

    (ROOT / "theme.txt").write_text(
        render_theme("", "#0b1632", "Prism Regular 28", "#deebff", "#ffffff", 56, 74, "48%", "26%"),
        encoding="utf-8",
    )
    presets = {
        "compact": render_theme("", "#0b1632", "Prism Regular 20", "#deebff", "#ffffff", 36, 50, "74%", "13%"),
        "4k": render_theme("", "#0b1632", "Prism Regular 36", "#deebff", "#ffffff", 72, 94, "42%", "29%"),
        "high-contrast": """title-text: ""
desktop-color: "#000000"
terminal-font: "Prism Regular 20"

+ label {
  top = 8%
  left = 10%
  width = 80%
  height = 6%
  align = "center"
  font = "Prism Bold 28"
  color = "#ffffff"
  text = "PRISMBOOT  ·  HIGH CONTRAST"
}

+ boot_menu {
  left = 15%
  top = 20%
  width = 70%
  height = 58%
  item_font = "Prism Regular 28"
  item_color = "#ffffff"
  selected_item_color = "#000000"
  selected_item_color = "#ffff00"
  icon_width = 48
  icon_height = 48
  item_icon_space = 20
  item_height = 68
  item_padding = 10
  item_spacing = 8
}

+ label {
  id = "__timeout__"
  left = 15%
  top = 82%
  width = 70%
  height = 5%
  align = "center"
  font = "Prism Regular 24"
  color = "#ffff00"
  text = "Starting in %d s  (press any arrow to pause)"
}
""",
    }
    for name, content in presets.items():
        d = PRESETS / name
        d.mkdir(parents=True, exist_ok=True)
        (d / "theme.txt").write_text(content.replace('  selected_item_color = "#000000"\n', ""), encoding="utf-8")


def main() -> None:
    ICONS.mkdir(parents=True, exist_ok=True)
    manifest = {"license": "Apache-2.0", "origin": "Original geometric icons generated by theme/build_theme.py", "icons": {}}
    for name, (bg, fg, glyph) in sorted(DISTRO_SPECS.items()):
        img = draw_icon(name, bg, fg, glyph, size=128)
        out = ICONS / f"{name}.png"
        img.save(out, "PNG", optimize=True)
        manifest["icons"][name] = {"file": out.name, "size": 128, "accent": bg}
    (ICONS / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    fonts = generate_fonts()
    write_theme_presets()
    print(f"Generated {len(DISTRO_SPECS)} icons, {len(fonts)} .pf2 fonts, and 4 theme configs.")


if __name__ == "__main__":
    main()
