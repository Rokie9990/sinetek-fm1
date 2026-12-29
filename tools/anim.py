# SPDX-License-Identifier: MPL-2.0
"""L'animation de demarrage : anim.py IMAGE.gif SORTIE.h [APERCU.png]   (demande Pillow : PYTHONPATH)
La partie qui bouge ou n'est pas noire, a la largeur de l'ecran (240), 256 couleurs au plus.
Chaque ligne : un nombre de traits, puis (x, longueur, couleur). La premiere image est complete, les autres ne disent que
ce qui change par rapport a elle."""
import sys
from PIL import Image

LARGE, HAUT = 240, 240
g = Image.open(sys.argv[1])
im, ms = [], []
for k in range(g.n_frames):
    g.seek(k)
    im.append(g.convert("RGB"))
    ms.append(g.info.get("duration") or 60)
# le cadre : tout ce qui n'est pas noir, dans toutes les images
b = [f.point(lambda v: 255 if v > 24 else 0).convert("L").getbbox() for f in im]
b = [x for x in b if x]
c = (min(x[0] for x in b), min(x[1] for x in b), max(x[2] for x in b), max(x[3] for x in b))
e = min(LARGE / (c[2] - c[0]), HAUT / (c[3] - c[1]))
w, h = round((c[2] - c[0]) * e), round((c[3] - c[1]) * e)
im = [f.crop(c).resize((w, h), Image.BOX) for f in im]
t = Image.new("RGB", (w, h * len(im)))
for k, f in enumerate(im):
    t.paste(f, (0, k * h))
q = t.quantize(256, method=Image.MEDIANCUT, dither=Image.NONE)
p = (q.getpalette() + [0] * 768)[:768]
px = q.tobytes()
pal = [(p[3 * i] >> 3) << 11 | (p[3 * i + 1] >> 2) << 5 | p[3 * i + 2] >> 3 for i in range(256)]
pal = [(v & 255) << 8 | v >> 8 for v in pal]                       # l'ordre de l'ecran
noir = {i for i in range(256) if pal[i] == 0}
o, at = bytearray(), []
for k in range(len(im)):
    at.append(len(o))
    for y in range(h):
        r, z = px[(k * h + y) * w:(k * h + y + 1) * w], px[y * w:(y + 1) * w]
        s, x = [], 0
        while x < w:
            if (r[x] in noir) if k == 0 else pal[r[x]] == pal[z[x]]:
                x += 1
                continue
            n = 1
            while x + n < w and r[x + n] == r[x] and n < 255 and not (k and pal[r[x + n]] == pal[z[x + n]]):
                n += 1
            s.append((x, n, r[x]))
            x += n
        assert len(s) < 256
        o.append(len(s))
        for a in s:
            o += bytes(a)
with open(sys.argv[2], "w", newline="\n") as f:
    f.write("/* fabrique par tools/anim.py */\n#pragma once\n#include <stdint.h>\n")
    f.write(f"enum {{ ANIM_N = {len(im)}, ANIM_W = {w}, ANIM_H = {h}, ANIM_MS = {round(sum(ms) / len(ms))} }};\n")
    f.write("static const uint16_t ANIM_PAL[256] = {" + ",".join(map(str, pal)) + "};\n")
    f.write("static const uint32_t ANIM_AT[ANIM_N] = {" + ",".join(map(str, at)) + "};\n")
    f.write("static const uint8_t ANIM[] = {" + ",".join(map(str, o)) + "};\n")
print(f"{len(im)} images {w} x {h}, {len(o)} octets")
if len(sys.argv) > 3:
    v = q.convert("RGB").crop((0, 0, w, h))
    v.resize((w * 3, h * 3), Image.NEAREST).save(sys.argv[3])
