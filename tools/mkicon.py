#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Draws the app's icons (metadata/icon16.png, icon32.png, icon64.png): a
# penguin that jumps over an ice block. Own art, nothing from the game. Run
# from the repository root.
from PIL import Image, ImageDraw

S = 16  # drawn at 64 units, S times as large, then made small


def p(*xy):
    return [(x * S, y * S) for x, y in xy]


def r(*v):
    return tuple(x * S for x in v)


img = Image.new("RGBA", (64 * S, 64 * S), (0, 0, 0, 0))
mask = Image.new("L", img.size, 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, 64 * S - 1, 64 * S - 1), 10 * S, fill=255)
art = Image.new("RGBA", img.size, (92, 140, 226, 255))
d = ImageDraw.Draw(art)
d.ellipse(r(-6, 6, 18, 18), fill=(222, 236, 255, 255))
d.ellipse(r(6, 2, 24, 16), fill=(222, 236, 255, 255))
# ice, with snow on it
d.rectangle(r(0, 52, 64, 64), fill=(122, 206, 244, 255))
d.rectangle(r(0, 50, 64, 54), fill=(250, 253, 255, 255))
d.polygon(p((8, 58), (14, 56), (12, 62)), fill=(178, 230, 252, 255))
d.polygon(p((40, 60), (48, 57), (46, 63)), fill=(178, 230, 252, 255))
# feet, wings, body, belly, eyes, beak
d.ellipse(r(16, 43, 31, 51), fill=(250, 160, 30, 255))
d.ellipse(r(34, 43, 49, 51), fill=(250, 160, 30, 255))
d.polygon(p((18, 24), (4, 14), (7, 24), (18, 36)), fill=(24, 26, 34, 255))
d.polygon(p((46, 24), (60, 14), (57, 24), (46, 36)), fill=(24, 26, 34, 255))
d.ellipse(r(15, 6, 49, 48), fill=(24, 26, 34, 255))
d.ellipse(r(21, 24, 43, 47), fill=(250, 250, 246, 255))
d.ellipse(r(22, 11, 32, 24), fill=(255, 255, 255, 255))
d.ellipse(r(32, 11, 42, 24), fill=(255, 255, 255, 255))
d.ellipse(r(27, 15, 31, 21), fill=(20, 20, 26, 255))
d.ellipse(r(33, 15, 37, 21), fill=(20, 20, 26, 255))
d.polygon(p((25, 23), (39, 23), (32, 31)), fill=(250, 160, 30, 255))
img.paste(art, (0, 0), mask)

for size in (16, 32, 64):
    img.resize((size, size), Image.LANCZOS).save(f"metadata/icon{size}.png")
