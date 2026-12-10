#!/usr/bin/env python3
"""Draws the LiveArea art: dark purple space, glowing particles and the game's atom (static/currencies/atom.svg from
Atom Clicker by Ayfri, GPLv3) with the title in Murecho (OFL).
Usage: make_art.py <repo root> <out_dir>  ->  icon0.png (128x128), livearea/contents/bg.png (840x500),
livearea/contents/startup.png (280x158). All saved as 8-bit palette PNGs (LiveArea needs them)."""
import io, math, os, random, sys
import cairosvg
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "..", "assets", "fonts", "Murecho-ExtraBold.ttf")


def space(W, H, seed=3):
    im = Image.new("RGBA", (W, H))
    d = ImageDraw.Draw(im)
    for y in range(H):
        t = y / H
        c = (int(26 + 20 * t), int(10 + 6 * t), int(48 + 30 * t))
        d.line([(0, y), (W, y)], fill=c + (255,))
    glow = Image.new("RGBA", (W, H))
    gd = ImageDraw.Draw(glow)
    rnd = random.Random(seed)
    for c in [(140, 60, 220), (60, 120, 255), (200, 70, 200), (90, 60, 200)]:
        x, y, r = rnd.random() * W, rnd.random() * H, (0.18 + rnd.random() * 0.2) * W
        gd.ellipse([x - r, y - r, x + r, y + r], fill=c + (70,))
    im = Image.alpha_composite(im, glow.filter(ImageFilter.GaussianBlur(W * 0.07)))
    d = ImageDraw.Draw(im)
    for _ in range(int(W * H / 2500)):
        x, y = rnd.random() * W, rnd.random() * H
        s = rnd.random() * 1.6 * W / 840 + 0.4
        a = int(80 + rnd.random() * 175)
        d.ellipse([x - s, y - s, x + s, y + s], fill=(220, 210, 255, a))
    return im


def atom(root, size):
    svg = open(os.path.join(root, "static", "currencies", "atom.svg")).read()
    return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg.encode(), output_width=size, output_height=size))).convert("RGBA")


def glowing_atom(root, im, cx, cy, size):
    g = Image.new("RGBA", im.size)
    gd = ImageDraw.Draw(g)
    r = size * 0.55
    gd.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(110, 150, 255, 120))
    im = Image.alpha_composite(im, g.filter(ImageFilter.GaussianBlur(size * 0.18)))
    a = atom(root, size)
    halo = a.filter(ImageFilter.GaussianBlur(size * 0.03))
    im.alpha_composite(halo, (int(cx - size / 2), int(cy - size / 2)))
    im.alpha_composite(a, (int(cx - size / 2), int(cy - size / 2)))
    return im


def text(im, s, cx, cy, px, fill=(245, 236, 255, 255)):
    f = ImageFont.truetype(FONT, px)
    d = ImageDraw.Draw(im)
    w = d.textlength(s, font=f)
    sh = Image.new("RGBA", im.size)
    ImageDraw.Draw(sh).text((cx - w / 2, cy), s, font=f, fill=(150, 90, 255, 200))
    im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(px * 0.15)))
    d.text((cx - w / 2, cy), s, font=f, fill=fill)


def pal(im):
    return im.convert("RGB").quantize(256, method=Image.MEDIANCUT, dither=Image.FLOYDSTEINBERG)


def main(root, out):
    os.makedirs(os.path.join(out, "livearea", "contents"), exist_ok=True)
    bg = glowing_atom(root, space(840, 500), 420, 205, 300)
    text(bg, "Atom Clicker", 420, 380, 64)
    pal(bg).save(os.path.join(out, "livearea", "contents", "bg.png"))
    st = glowing_atom(root, space(280, 158, 7), 62, 79, 110)
    text(st, "Atom", 190, 30, 38)
    text(st, "Clicker", 190, 78, 38)
    pal(st).save(os.path.join(out, "livearea", "contents", "startup.png"))
    ic = glowing_atom(root, space(128, 128, 11), 64, 64, 104)
    pal(ic).save(os.path.join(out, "icon0.png"))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
