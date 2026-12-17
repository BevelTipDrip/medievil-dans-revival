#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Draws the port's own icon (a gravestone under a crescent moon) and writes launcher/medievil.png (256 px) and
launcher/medievil.ico (16-256 px). The picture is this project's own drawing: it holds none of the game's artwork
(GitHub issue #15). The game's real icon is shown from the player's copy (sce_sys/icon0.png) wherever the launcher
can: its window, the game window and the shortcuts it makes.

    python3 packaging/icon/make_icon.py        (needs Pillow)
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent.parent
N = 1024  # drawn large, scaled down


def layer():
    return Image.new('RGBA', (N, N), (0, 0, 0, 0))


def gradient(top, bottom):
    column = Image.new('RGBA', (1, N))
    for y in range(N):
        t = y / (N - 1)
        column.putpixel((0, y), tuple(round(top[i] + (bottom[i] - top[i]) * t) for i in range(3)) + (255,))
    return column.resize((N, N))


def draw(detail=True):
    """The icon at N x N; `detail` off leaves out the stars and the engraving (the 16 and 24 px sizes)."""
    tile = Image.new('L', (N, N), 0)
    ImageDraw.Draw(tile).rounded_rectangle((20, 20, N - 20, N - 20), radius=200, fill=255)
    image = gradient((34, 44, 92), (9, 11, 26))
    # The moon: a disc with a second disc cut out of it, and a soft glow behind.
    moon = Image.new('L', (N, N), 0)
    d = ImageDraw.Draw(moon)
    d.ellipse((560, 130, 880, 450), fill=255)
    d.ellipse((640, 96, 960, 416), fill=0)
    glow = layer()
    glow.paste((250, 236, 170, 90), (0, 0, N, N), moon.filter(ImageFilter.GaussianBlur(46)))
    image.alpha_composite(glow)
    image.paste((246, 236, 188, 255), (0, 0, N, N), moon)
    d = ImageDraw.Draw(image)
    if detail:
        for x, y, r in ((236, 196, 9), (404, 132, 6), (160, 400, 7), (500, 300, 5), (880, 560, 7), (316, 322, 5),
                        (770, 640, 5), (118, 600, 5)):
            d.ellipse((x - r, y - r, x + r, y + r), fill=(226, 228, 244, 255))
    # The hill behind the stone, then the stone: a dark edge, a lighter face, a shaded right side.
    d.ellipse((-160, 760, 1184, 1400), fill=(24, 52, 44, 255))
    stone, face, shade, cut = (84, 92, 108, 255), (158, 168, 184, 255), (124, 134, 152, 255), (92, 100, 118, 255)
    left, right, top, bottom = 292, 732, 318, 868
    radius = (right - left) // 2
    d.pieslice((left, top, right, top + 2 * radius), 180, 360, fill=stone)
    d.rectangle((left, top + radius, right, bottom), fill=stone)
    inset = 30
    d.pieslice((left + inset, top + inset, right - inset, top + 2 * radius - inset), 180, 360, fill=face)
    d.rectangle((left + inset, top + radius, right - inset, bottom), fill=face)
    side = layer()
    ds = ImageDraw.Draw(side)
    ds.pieslice((left + inset, top + inset, right - inset, top + 2 * radius - inset), 270, 360, fill=shade)
    ds.rectangle((right - inset - 96, top + radius, right - inset, bottom), fill=shade)
    hole = Image.new('L', (N, N), 0)
    ImageDraw.Draw(hole).rectangle((right - inset - 96, 0, N, N), fill=255)
    image.paste(side, (0, 0), Image.composite(side.getchannel('A'), Image.new('L', (N, N), 0), hole))
    d = ImageDraw.Draw(image)
    if detail:
        d.rounded_rectangle((490, 470, 534, 712), radius=8, fill=cut)
        d.rounded_rectangle((424, 536, 600, 580), radius=8, fill=cut)
    # Grass in front of the stone's foot.
    d.ellipse((-220, 820, 1244, 1500), fill=(34, 74, 58, 255))
    if detail:
        for x in range(250, 800, 46):
            d.polygon(((x, 850), (x + 14, 800 + (x * 7) % 26), (x + 28, 850)), fill=(34, 74, 58, 255))
    out = layer()
    out.paste(image, (0, 0), tile)
    return out


def main():
    full, plain = draw(True), draw(False)
    full.resize((256, 256), Image.LANCZOS).save(ROOT / 'launcher' / 'medievil.png')
    sizes = (16, 24, 32, 48, 64, 128, 256)
    frames = [(plain if size <= 24 else full).resize((size, size), Image.LANCZOS) for size in sizes]
    frames[-1].save(ROOT / 'launcher' / 'medievil.ico', format='ICO', sizes=[(s, s) for s in sizes],
                    append_images=frames[:-1])
    print('launcher/medievil.png, launcher/medievil.ico written')


if __name__ == '__main__':
    main()
