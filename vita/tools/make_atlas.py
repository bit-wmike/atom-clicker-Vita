#!/usr/bin/env python3
"""Builds the sprite atlas for the Vita port.
- Icons: the original game's SVG icons (Atom Clicker by Ayfri, GPLv3): static/currencies/*.svg and the inline SVGs of
  src/lib/components/icons/**/*.svelte, rasterized with cairosvg. Svelte icons are rendered in their default colour
  (white when it is "currentColor" so the game can tint them).
- Particles: Kenney Particle Pack (CC0), white with alpha from brightness.
Usage: make_atlas.py <repo root> <out.raw> <out.h>   (raw = "PRAW", w, h as uint32 LE, then RGBA rows)"""
import io, os, re, struct, sys
import cairosvg
import json
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
PART = os.path.join(HERE, "..", "assets", "src_art", "particles")
W, H = 1024, 1024
CUR_COLORS = {"Atoms": "#60a5fa", "Electrons": "#4ade80", "Protons": "#f87171", "Photons": "#facc15"}
CURRENCIES = ["atom", "electron", "proton", "photon", "excited-photon", "higgs-boson", "decay-events", "white-light",
              "red-light", "green-light", "blue-light"]
ICONS = ["Atom", "Electron", "Overdrive", "Electronize", "Protonise", "Ionize", "Quark", "Starlight", "WhiteLight",
         "GitHub", "Discord"]
GENS = ["Molecule", "Crystal", "Nanostructure", "Microorganism", "Rock", "Planet", "Star", "NeutronStar", "BlackHole"]
# Lucide line icons (ISC, the original's icon set) for the tab bar and the achievement categories
LUCIDE = ["factory", "arrow-big-up", "network", "rotate-ccw", "sliders-horizontal", "bot", "trophy", "sparkles", "rainbow",
          "radiation", "telescope", "grid-3x3", "shopping-bag", "list-checks", "lightbulb", "mouse-pointer-click", "clock",
          "zap", "star", "atom", "orbit"]
PARTICLES = ["circle_02", "circle_05", "star_06", "star_07", "star_08", "star_05", "magic_03", "twirl_01",
             "trace_06", "flare_01", "light_01", "window_04"]


def svelte_svg(path):
    src = open(path, encoding="utf-8").read()
    m = re.search(r"color\s*=\s*'([^']+)'", src)
    color = m.group(1) if m and m.group(1).startswith("#") else "#ffffff"
    if "<SvgIcon" in src:  # wrapper component: 24x24 viewBox, stroke in the colour, no fill
        body = src[src.index(">", src.index("<SvgIcon")) + 1:src.rindex("</SvgIcon>")]
        svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke={color} '
               'stroke-linecap="round" stroke-linejoin="round">' + body + "</svg>")
    else:
        svg = src[src.index("<svg"):src.rindex("</svg>") + 6]
    svg = re.sub(r"<!--.*?-->", "", svg, flags=re.S)
    svg = svg.replace("{...props}", "").replace("{color}", '"%s"' % color).replace("{size}", '"24"')
    svg = re.sub(r"(stroke|fill)=\{[^}]*\}", r'\1="#ffffff"', svg)
    svg = re.sub(r"\{[^}]*\}", '"0"', svg)
    svg = svg.replace("currentColor", "#ffffff")
    return svg


def lucide_svg(root, name):
    src = open(os.path.join(root, "node_modules", "@lucide", "svelte", "dist", "icons", name + ".svelte")).read()
    data = json.loads(re.search(r"__iconData = (\{.*?\});", src).group(1))
    body = "".join("<%s %s/>" % (tag, " ".join('%s="%s"' % kv for kv in attrs.items())) for tag, attrs in data["node"])
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="#ffffff" stroke-width="2" '
            'stroke-linecap="round" stroke-linejoin="round">' + body + "</svg>")


def render(svg, size):
    png = cairosvg.svg2png(bytestring=svg.encode(), output_width=size, output_height=size)
    return Image.open(io.BytesIO(png)).convert("RGBA")


def particle(name, size):
    im = Image.open(os.path.join(PART, name + ".png")).convert("RGBA")
    r, g, b, a = im.split()
    lum = Image.merge("RGB", (r, g, b)).convert("L")
    alpha = lum if a.getextrema() == (255, 255) else a
    white = Image.new("RGBA", im.size, (255, 255, 255, 0))
    white.putalpha(alpha)
    return white.resize((size, size), Image.LANCZOS)


def main(root, out_raw, out_h):
    atlas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    rects = []
    cur = [0, 0, 0]  # x, y, row height

    def put(name, im):
        w, h = im.size
        if cur[0] + w > W:
            cur[0] = 0; cur[1] += cur[2] + 2; cur[2] = 0
        atlas.paste(im, (cur[0] + 1, cur[1] + 1))
        rects.append((name, cur[0] + 1, cur[1] + 1, w, h))
        cur[0] += w + 2; cur[2] = max(cur[2], h)

    icons = os.path.join(root, "src", "lib", "components", "icons")
    put("ATOM_BIG", render(open(os.path.join(root, "static", "currencies", "atom.svg")).read(), 256))
    put("PHOTON_BIG", render(open(os.path.join(root, "static", "currencies", "photon.svg")).read(), 128))
    put("HIGGS_BIG", render(open(os.path.join(root, "static", "currencies", "higgs-boson.svg")).read(), 128))
    for c in CURRENCIES:
        put("C_" + c.upper().replace("-", "_"), render(open(os.path.join(root, "static", "currencies", c + ".svg")).read(), 64))
    for i in ICONS:
        put("I_" + i.upper(), render(svelte_svg(os.path.join(icons, i + ".svelte")), 64))
    for g in GENS:
        put("G_" + g.upper(), render(svelte_svg(os.path.join(icons, "generators", g + ".svelte")), 64))
    for n in LUCIDE:
        put("L_" + n.upper().replace("-", "_"), render(lucide_svg(root, n), 64))
    cur[0] = W  # new row
    for p in PARTICLES:
        put("P_" + p.upper(), particle(p, 124))

    with open(out_raw, "wb") as f:
        f.write(b"PRAW" + struct.pack("<II", W, H))
        f.write(atlas.tobytes())
    with open(out_h, "w") as f:
        f.write("// generated by tools/make_atlas.py - do not edit\n#pragma once\n")
        f.write("#define ATLAS_W %d\n#define ATLAS_H %d\nenum {\n" % (W, H))
        for r in rects:
            f.write("  SPR_%s,\n" % r[0])
        f.write("  SPR_COUNT\n};\nstatic const unsigned short SPR_RECT[SPR_COUNT][4] = {\n")
        for r in rects:
            f.write("  { %d, %d, %d, %d },\n" % r[1:])
        f.write("};\n")
    atlas.save(os.path.splitext(out_raw)[0] + "_preview.png")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2], sys.argv[3])
