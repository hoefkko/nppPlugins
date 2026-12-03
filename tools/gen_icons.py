#!/usr/bin/env python3
# Notepad++ plugins: Document Pane and Command Palette
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Generates the plugins' icons from simple vector drawings:
#   DocumentPane/res/*.ico, DocumentPane/res/pane_toolbar.bmp
#   CommandPalette/res/*.ico
#   Shared/res/{modified,readonly,untitled}.ico (used by both) Every icon is drawn 4x supersampled for each size and then
# downsampled, so small sizes stay crisp. Requires Pillow.
#
#   python tools/gen_icons.py
#
# Light variants use a dark glyph colour, dark variants a light one.

import os
import sys

from PIL import Image, ImageDraw

SIZES = [16, 20, 24, 32, 40, 48, 64, 256]
SS = 4  # supersampling factor
U = 64.0  # drawing units: every icon is drawn on a 64 x 64 grid

LIGHT = {"fg": (64, 64, 64, 255), "accent": (30, 120, 215, 255), "paper": (255, 255, 255, 255)}
DARK = {"fg": (222, 222, 222, 255), "accent": (96, 176, 255, 255), "paper": (60, 60, 60, 255)}


class Pen:
    def __init__(self, draw, size):
        self.d = draw
        self.k = size * SS / U

    def p(self, x, y):
        return (x * self.k, y * self.k)

    def w(self, width):
        return max(1, int(round(width * self.k)))

    def rect(self, x0, y0, x1, y1, outline=None, fill=None, width=4, radius=0):
        box = [self.p(x0, y0), self.p(x1, y1)]
        if radius:
            self.d.rounded_rectangle(box, radius=radius * self.k, outline=outline, fill=fill,
                                     width=self.w(width) if outline else 0)
        else:
            self.d.rectangle(box, outline=outline, fill=fill, width=self.w(width) if outline else 0)

    def line(self, pts, color, width=4):
        self.d.line([self.p(*q) for q in pts], fill=color, width=self.w(width), joint="curve")
        r = width * self.k / 2
        for q in (pts[0], pts[-1]):
            x, y = self.p(*q)
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=color)

    def poly(self, pts, fill=None, outline=None, width=4):
        self.d.polygon([self.p(*q) for q in pts], fill=fill, outline=outline,
                       width=self.w(width) if outline else 1)

    def ellipse(self, x0, y0, x1, y1, outline=None, fill=None, width=4):
        self.d.ellipse([self.p(x0, y0), self.p(x1, y1)], outline=outline, fill=fill,
                       width=self.w(width) if outline else 0)


# ---- drawings -----------------------------------------------------------------

def page(pen, c, x0=12, y0=6, x1=52, y1=58, fold=12, fill=None):
    pts = [(x0, y0), (x1 - fold, y0), (x1, y0 + fold), (x1, y1), (x0, y1)]
    pen.poly(pts, fill=fill if fill else c["paper"])
    pen.line(pts + [(x0, y0)], c["fg"], 4)
    pen.line([(x1 - fold, y0), (x1 - fold, y0 + fold), (x1, y0 + fold)], c["fg"], 4)


def draw_pane(pen, c):
    pen.rect(6, 8, 58, 56, outline=c["fg"], fill=c["paper"], width=4, radius=6)
    pen.rect(12, 15, 52, 24, fill=c["accent"], radius=2)
    pen.line([(14, 33), (48, 33)], c["fg"], 4)
    pen.line([(14, 44), (42, 44)], c["fg"], 4)


def draw_new(pen, c):
    page(pen, c, 10, 6, 46, 58)
    pen.line([(50, 34), (50, 58)], c["accent"], 6)
    pen.line([(38, 46), (62, 46)], c["accent"], 6)


def draw_open(pen, c):
    pen.poly([(6, 14), (24, 14), (30, 20), (54, 20), (54, 52), (6, 52)], fill=c["paper"])
    pen.line([(6, 52), (6, 14), (24, 14), (30, 20), (54, 20), (54, 28)], c["fg"], 4)
    pen.poly([(6, 52), (16, 30), (62, 30), (52, 52)], fill=c["accent"])
    pen.line([(6, 52), (16, 30), (62, 30), (52, 52), (6, 52)], c["fg"], 4)


def floppy(pen, c, body, label, x0=8, y0=8, x1=56, y1=56):
    pen.poly([(x0, y0), (x1 - 10, y0), (x1, y0 + 10), (x1, y1), (x0, y1)], fill=body)
    pen.line([(x0, y0), (x1 - 10, y0), (x1, y0 + 10), (x1, y1), (x0, y1), (x0, y0)], c["fg"], 4)
    pen.rect(x0 + 10, y0, x1 - 16, y0 + 14, fill=label)
    pen.line([(x0 + 10, y0), (x0 + 10, y0 + 14), (x1 - 16, y0 + 14), (x1 - 16, y0)], c["fg"], 3)
    pen.rect(x0 + 8, y1 - 20, x1 - 8, y1, fill=label)
    pen.line([(x0 + 8, y1), (x0 + 8, y1 - 20), (x1 - 8, y1 - 20), (x1 - 8, y1)], c["fg"], 3)


def draw_save(pen, c):
    floppy(pen, c, c["accent"], c["paper"])


def draw_saveas(pen, c):
    floppy(pen, c, c["accent"], c["paper"], 4, 4, 46, 46)
    # pencil
    pen.line([(36, 58), (60, 34)], c["fg"], 9)
    pen.line([(36, 58), (60, 34)], c["paper"], 4)
    pen.poly([(30, 62), (33, 52), (40, 59)], fill=c["fg"])


def draw_prev(pen, c):
    pen.line([(32, 54), (32, 14)], c["fg"], 6)
    pen.line([(14, 30), (32, 12), (50, 30)], c["accent"], 7)


def draw_next(pen, c):
    pen.line([(32, 10), (32, 50)], c["fg"], 6)
    pen.line([(14, 34), (32, 52), (50, 34)], c["accent"], 7)


def draw_showactive(pen, c):
    pen.ellipse(10, 10, 54, 54, outline=c["fg"], width=4)
    pen.ellipse(24, 24, 40, 40, fill=c["accent"])
    for a, b in (((32, 2), (32, 12)), ((32, 52), (32, 62)), ((2, 32), (12, 32)), ((52, 32), (62, 32))):
        pen.line([a, b], c["fg"], 4)


def draw_modified(pen, _c):
    # Red "unsaved" disk, readable on light and dark backgrounds.
    c = {"fg": (140, 20, 20, 255), "paper": (255, 255, 255, 255)}
    floppy(pen, c, (230, 57, 53, 255), (255, 235, 235, 255), 6, 6, 58, 58)


def draw_readonly(pen, _c):
    shackle = (120, 120, 120, 255)
    body = (242, 169, 59, 255)
    edge = (130, 80, 10, 255)
    pen.line([(20, 30), (20, 18)], shackle, 7)
    pen.line([(44, 30), (44, 18)], shackle, 7)
    pen.d.arc([pen.p(20, 6), pen.p(44, 30)], start=180, end=360, fill=shackle, width=pen.w(7))
    pen.rect(10, 28, 54, 60, outline=edge, fill=body, width=3, radius=5)
    pen.ellipse(28, 36, 36, 44, fill=edge)
    pen.line([(32, 42), (32, 52)], edge, 5)


def draw_untitled(pen, _c):
    c = {"fg": (110, 110, 110, 255), "paper": (255, 255, 255, 255)}
    page(pen, c, 12, 4, 52, 60)
    for y in (26, 36, 46):
        pen.line([(20, y), (44, y)], (150, 150, 150, 255), 3)


# ---- Command Palette glyphs ---------------------------------------------------

def draw_palette(pen, c):
    pen.rect(6, 10, 58, 54, outline=c["fg"], width=4, radius=6)
    pen.rect(12, 16, 52, 26, fill=c["accent"], radius=2)
    for y in (34, 42):
        pen.line([(14, y), (46, y)], c["fg"], 3)


def draw_action(pen, c):
    pen.poly([(36, 4), (14, 36), (30, 36), (24, 60), (50, 24), (34, 24), (40, 4)], fill=c["accent"])


def draw_documents(pen, c):
    page(pen, c, 20, 4, 56, 48, fold=10)
    page(pen, c, 8, 16, 44, 60, fold=10)
    pen.line([(16, 36), (34, 36)], c["accent"], 4)
    pen.line([(16, 46), (30, 46)], c["accent"], 4)


def draw_folder(pen, c):
    pen.poly([(6, 14), (24, 14), (30, 20), (58, 20), (58, 52), (6, 52)], fill=c["paper"])
    pen.line([(6, 52), (6, 14), (24, 14), (30, 20), (58, 20), (58, 52), (6, 52)], c["fg"], 4)
    pen.line([(6, 28), (58, 28)], c["accent"], 4)


def draw_transform(pen, c):
    pen.line([(8, 22), (50, 22)], c["fg"], 5)
    pen.line([(40, 12), (52, 22), (40, 32)], c["fg"], 5)
    pen.line([(56, 44), (14, 44)], c["accent"], 5)
    pen.line([(24, 34), (12, 44), (24, 54)], c["accent"], 5)


def draw_goto(pen, c):
    pen.line([(10, 32), (44, 32)], c["fg"], 5)
    pen.line([(32, 18), (46, 32), (32, 46)], c["fg"], 5)
    pen.line([(54, 12), (54, 52)], c["accent"], 5)


def draw_language(pen, c):
    pen.line([(22, 10), (14, 14), (14, 28), (8, 32), (14, 36), (14, 50), (22, 54)], c["fg"], 4)
    pen.line([(42, 10), (50, 14), (50, 28), (56, 32), (50, 36), (50, 50), (42, 54)], c["fg"], 4)
    pen.ellipse(27, 27, 37, 37, fill=c["accent"])


def draw_session(pen, c):
    pen.rect(18, 6, 56, 46, outline=c["fg"], fill=c["paper"], width=4, radius=3)
    pen.rect(8, 18, 46, 58, outline=c["fg"], fill=c["paper"], width=4, radius=3)
    pen.line([(16, 32), (38, 32)], c["accent"], 4)
    pen.line([(16, 42), (32, 42)], c["accent"], 4)


def draw_bookmark(pen, c):
    pen.poly([(16, 6), (48, 6), (48, 58), (32, 44), (16, 58)], fill=c["accent"])


def draw_search(pen, c):
    pen.ellipse(8, 8, 40, 40, outline=c["fg"], width=5)
    pen.line([(36, 36), (56, 56)], c["accent"], 7)


def draw_recent(pen, c):
    pen.ellipse(8, 8, 56, 56, outline=c["fg"], width=4)
    pen.line([(32, 16), (32, 32), (44, 40)], c["accent"], 5)


def draw_help(pen, c):
    pen.ellipse(6, 6, 58, 58, outline=c["fg"], width=4)
    pen.d.arc([pen.p(22, 14), pen.p(42, 34)], start=180, end=90, fill=c["accent"], width=pen.w(6))
    pen.line([(32, 34), (32, 40)], c["accent"], 6)
    pen.ellipse(29, 45, 35, 51, fill=c["accent"])


PALETTE_ICONS = {
    "palette": draw_palette,
    "action": draw_action,
    "documents": draw_documents,
    "folder": draw_folder,
    "transform": draw_transform,
    "goto": draw_goto,
    "language": draw_language,
    "session": draw_session,
    "bookmark": draw_bookmark,
    "search": draw_search,
    "recent": draw_recent,
    "help": draw_help,
}

ICONS = {
    "pane": draw_pane,
    "new": draw_new,
    "open": draw_open,
    "save": draw_save,
    "saveas": draw_saveas,
    "prev": draw_prev,
    "next": draw_next,
    "showactive": draw_showactive,
}
SINGLE = {
    "modified": draw_modified,
    "readonly": draw_readonly,
    "untitled": draw_untitled,
}


def render(fn, colors, size):
    big = Image.new("RGBA", (size * SS, size * SS), (0, 0, 0, 0))
    fn(Pen(ImageDraw.Draw(big), size), colors)
    return big.resize((size, size), Image.LANCZOS)


def save_ico(path, fn, colors):
    images = [render(fn, colors, s) for s in SIZES]
    images[-1].save(path, format="ICO", sizes=[(s, s) for s in SIZES], append_images=images[:-1])


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    pane = os.path.join(root, "DocumentPane", "res")
    palette = os.path.join(root, "CommandPalette", "res")
    shared = os.path.join(root, "Shared", "res")
    for d in (pane, palette, shared):
        os.makedirs(d, exist_ok=True)
    for name, fn in ICONS.items():
        save_ico(os.path.join(pane, f"{name}_light.ico"), fn, LIGHT)
        save_ico(os.path.join(pane, f"{name}_dark.ico"), fn, DARK)
    for name, fn in PALETTE_ICONS.items():
        save_ico(os.path.join(palette, f"{name}_light.ico"), fn, LIGHT)
        save_ico(os.path.join(palette, f"{name}_dark.ico"), fn, DARK)
    for name, fn in SINGLE.items():
        save_ico(os.path.join(shared, f"{name}.ico"), fn, LIGHT)

    # 16x16 bitmap for Notepad++'s "standard icons" toolbar: light grey
    # (192,192,192) is mapped to the button face by LR_LOADMAP3DCOLORS.
    img = render(draw_pane, LIGHT, 16)
    bmp = Image.new("RGB", (16, 16), (192, 192, 192))
    bmp.paste(img, (0, 0), img)
    bmp.save(os.path.join(pane, "pane_toolbar.bmp"))

    # Preview sheet (not used by the build).
    themed = dict(ICONS)
    themed.update(PALETTE_ICONS)
    names = list(themed) + list(SINGLE)
    sheet = Image.new("RGBA", (len(names) * 40 + 8, 2 * 40 + 8), (255, 255, 255, 255))
    dark_bg = Image.new("RGBA", (len(names) * 40 + 8, 44), (32, 32, 32, 255))
    sheet.paste(dark_bg, (0, 44))
    for i, n in enumerate(names):
        fn = themed.get(n) or SINGLE[n]
        sheet.alpha_composite(render(fn, LIGHT, 32), (8 + i * 40, 6))
        sheet.alpha_composite(render(fn, DARK if n in themed else LIGHT, 32), (8 + i * 40, 50))
    sheet.save(os.path.join(root, "tools", "icons_preview.png"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
