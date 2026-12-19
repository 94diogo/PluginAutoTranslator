"""Plugin Auto Translator banner, same layout as the FAI and FAE banners and the MCM banner:
1280x208, the Canva scene (knight and mage at the camp, mountains and forest) on the left, the mod title in the
pixel lettering on the right over a soft dark fade, two short lines in the panel font with an arrow,
and light falling snow (a loop with no seam).

Source scene: arte/nexus/banner/canva/pat_cena_1280x208.png (Canva, 19/12/2026, reference banner_cena_canva.png).
Usage: python banner_pat_v2.py <out_base>
"""
import math
import os
import random
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
MCM_TOOLS = os.path.join(ROOT, "..", "MCMAutoTranslator", "arte", "tools")
FAE = r"C:\Users\diogo\Claude\Skyrim\Mods\FollowerAutoEquip\nexus\imagens"
sys.path.insert(0, os.path.join(FAE, "tools-edicao"))
sys.path.insert(0, os.path.abspath(MCM_TOOLS))
import fonte_painel as P  # noqa: E402
import titulo_pat  # noqa: E402

SCENE = os.path.join(ROOT, "arte", "nexus", "banner", "canva", "pat_cena_1280x208.png")
TITLE = os.path.join(ROOT, "arte", "nexus", "titulos", "titulo_pat_1x.png")

CREAM = (255, 240, 206)
AMBER = (232, 168, 84)
SHADOW = (8, 6, 16)
W, H = 1280, 208
FRAMES, MS = 36, 90
LINES = ["YOUR PLUGINS,", "IN YOUR LANGUAGE"]


def arrow(img, x, y, s, color):
    d = ImageDraw.Draw(img)
    for i, n in enumerate((1, 2, 3, 2, 1)):
        d.rectangle([x + s, y + i * s + s, x + n * s + s - 1, y + i * s + 2 * s - 1], fill=SHADOW)
        d.rectangle([x, y + i * s, x + n * s - 1, y + i * s + s - 1], fill=color)


def shade(img, x0, x1, strength):
    a = np.asarray(img).astype(np.float32)
    xs = np.arange(a.shape[1])
    k = np.clip((xs - x0) / max(1, x1 - x0), 0, 1) ** 1.6 * strength
    a[..., :3] *= (1 - k)[None, :, None]
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA")


def text_layer():
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    t = Image.open(TITLE).convert("RGBA")
    rs = [P.render(l, cell=3, color=CREAM, shadow=SHADOW) for l in LINES]
    bw = max([t.width] + [r.width + 4 + 26 for r in rs])
    x = W - 40 - bw
    bh = t.height + 10 + sum(r.height + 6 for r in rs) - 6
    y = (H - bh) // 2
    lay.alpha_composite(t, (x, y))
    y += t.height + 10
    for r in rs:
        lay.alpha_composite(r, (x + 4, y))
        last = (x + 4 + r.width + 10, y)
        y += r.height + 6
    arrow(lay, last[0], last[1], 3, AMBER)
    return lay, x


def main():
    out = sys.argv[1]
    if not os.path.exists(TITLE):
        titulo_pat.title().save(TITLE)
    base = Image.open(SCENE).convert("RGBA")
    txt, tx = text_layer()
    base = shade(base, tx - 170, W, 0.82)
    tb = txt.getbbox()
    tb = (tb[0] - 8, tb[1] - 6, tb[2] + 8, tb[3] + 6)
    rnd = random.Random(5)
    flakes = [(rnd.uniform(0, W), rnd.uniform(0, H), rnd.choice((1, 1, 2)), rnd.choice((2, 2, 3)),
               rnd.uniform(0, 2 * math.pi)) for _ in range(90)]
    frames = []
    for f in range(FRAMES):
        fr = base.copy()
        d = ImageDraw.Draw(fr)
        t = f / FRAMES
        for x0, y0, laps, sz, ph in flakes:
            y = (y0 + t * laps * (H + 10)) % (H + 10) - 5
            x = (x0 + 6 * math.sin(2 * math.pi * t + ph)) % W
            if tb[0] <= x <= tb[2] and tb[1] <= y <= tb[3]:
                continue
            c = (235, 240, 255) if sz == 3 else (190, 200, 230)
            d.rectangle([int(x), int(y), int(x) + sz - 1, int(y) + sz - 1], fill=c)
        fr.alpha_composite(txt)
        frames.append(fr.convert("RGB"))
    frames[0].save(out + ".webp", save_all=True, append_images=frames[1:], duration=MS, loop=0,
                   quality=84, method=6)
    frames[0].save(out + "_estatica.png")
    print(out, len(frames), "frames", round(os.path.getsize(out + ".webp") / 1024), "KB")


if __name__ == "__main__":
    main()
