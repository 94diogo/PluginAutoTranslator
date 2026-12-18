"""Plugin Auto Translator cover, built like the SKSE Menu cover (stacked title in the left column).
Scene (pixel art, followers, camp) from arte/capa_cena_bruta.png. The scene is moved 140 px to the
right (left edge padded with a mirrored copy of the forest) so the title has the left column.
Title letters: FAE/MCM pixel lettering; only G is drawn here (the FAE title has no G).

Usage: python capa_pat.py [out.png]   (default ../nexus/capa/capa_pat.png)
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "capa_cena_bruta.png")
OUT = os.path.join(HERE, "..", "nexus", "capa", "capa_pat.png")
FAE_EDIT = os.path.join(HERE, "..", "..", "..", "FollowerAutoEquip", "nexus", "imagens", "tools-edicao")  # sibling mod folder
MCM_TOOLS = os.path.join(HERE, "..", "..", "..", "MCMAutoTranslator", "arte", "tools")  # sibling mod folder
sys.path.insert(0, FAE_EDIT)
sys.path.insert(0, MCM_TOOLS)
import fonte_capa as F  # noqa: E402
import titulo_mcm as T  # noqa: E402

W, H = 1920, 1080
SHIFT = 140                                    # how far the scene moves right
LINES = ["PLUGIN", "AUTO", "TRANSLATOR"]
SCALES = [5, 8, 3]                             # justified block: PLUGIN ~725, AUTO ~776, TRANSLATOR ~723 px wide
GAP = 30
LEFT = 50

# Skyrim-style runes: stave + angular branches on a 0..1 box (hand-drawn approximations)
RUNES = {
    1: [[(0.3, 0), (0.3, 1)], [(0.3, 0.2), (0.9, 0)], [(0.3, 0.55), (0.9, 0.35)]],
    2: [[(0.3, 0), (0.3, 1)], [(0.3, 0.8), (0.9, 1)], [(0.3, 0.3), (0.9, 0.6)]],
    3: [[(0.3, 0), (0.3, 1)], [(0.3, 0.15), (0.9, 0.45)], [(0.3, 0.7), (0.9, 0.45)]],
    4: [[(0.3, 0), (0.3, 1)], [(0.3, 0.5), (0.0, 0.3)], [(0.3, 0.5), (0.0, 0.7)], [(0.3, 0.1), (0.9, 0.1)]],
    5: [[(0.3, 0), (0.3, 1)], [(0.3, 0.0), (0.9, 0.3)], [(0.3, 0.45), (0.9, 0.75)], [(0.3, 1), (0.9, 0.9)]],
    6: [[(0.3, 0), (0.3, 1)], [(0.3, 0.25), (0.0, 0.05)], [(0.3, 0.65), (0.9, 0.9)]],
}
# interior box of each speech bubble above the mage (x0, y0, x1, y1, before the shift) and its runes
BUBBLES = [((1086, 268, 1194, 352), [1, 2, 3]),
           ((1240, 222, 1380, 336), [4, 5, 6]),
           ((1420, 280, 1540, 372), [1, 4, 2])]
INK = (40, 22, 10)
PAPER = (240, 224, 190)


def draw_runes(img):
    d = ImageDraw.Draw(img)
    gw, gh, step = 30, 36, 38
    for (x0b, y0b, x1b, y1b), seq in BUBBLES:
        x0b, x1b = x0b + SHIFT, x1b + SHIFT
        cx, cy = (x0b + x1b) // 2, (y0b + y1b) // 2
        d.rectangle((x0b, y0b, x1b, y1b), fill=PAPER)   # clear the old marks inside the bubble
        x0 = cx - (len(seq) - 1) * step // 2 - gw // 2
        for i, r in enumerate(seq):
            ox, oy = x0 + i * step, cy - gh // 2
            for stroke in RUNES[r]:
                pts = [(ox + px * gw, oy + py * gh) for px, py in stroke]
                d.line(pts, fill=INK, width=4, joint="curve")


def cap_G():
    """G on the same construction as C: ring, opening on the right, bar and lower stem."""
    w = 21; m = np.zeros((F.H, w), bool)
    F._ring(m, 0, 0, w - 1, F.CAP - 1)
    m[9:F.CAP - 9, w - 6:w] = False
    m[15:18, 10:w] = True
    m[15:F.CAP - 9, w - 6:w] = True
    F._bevel(m, 0, 0, w - 1, F.CAP - 1)
    return m


def trim(im):
    a = np.asarray(im)[..., 3] > 0
    ys, xs = np.where(a.any(1))[0], np.where(a.any(0))[0]
    return im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))


def load_scene():
    img = Image.open(SRC).convert("RGB")
    if img.size != (W, H):
        s = max(W / img.width, H / img.height)
        img = img.resize((round(img.width * s), round(img.height * s)), Image.LANCZOS)
        x0, y0 = (img.width - W) // 2, (img.height - H) // 2
        img = img.crop((x0, y0, x0 + W, y0 + H))
    # move the scene right; the new left strip is a mirrored copy of the forest
    out = Image.new("RGB", (W, H))
    out.paste(img.crop((0, 0, SHIFT, H)).transpose(Image.FLIP_LEFT_RIGHT), (0, 0))
    out.paste(img.crop((0, 0, W - SHIFT, H)), (SHIFT, 0))
    return out


def main(out):
    img = load_scene()
    # darken the left side so the title reads
    a = np.asarray(img).astype(float)
    xs = np.arange(W)[None, :]
    k = np.clip(1 - xs / (W * 0.5), 0, 1) ** 1.3 * 0.5
    a[..., :3] *= (1 - k[..., None])
    img = Image.fromarray(a.astype(np.uint8)).convert("RGBA")
    draw_runes(img)

    caps = T.build_caps()
    caps["G"] = cap_G()
    words = []
    for line, sc in zip(LINES, SCALES):
        t = trim(F.render(line, caps))
        words.append(t.resize((t.width * sc, t.height * sc), Image.NEAREST))
    total = sum(t.height for t in words) + GAP * (len(words) - 1)
    y = (H - total) // 2
    for t in words:
        img.alpha_composite(t, (LEFT, y))
        y += t.height + GAP
    os.makedirs(os.path.dirname(out), exist_ok=True)
    img.convert("RGB").save(out)
    print("ok", out, [t.size for t in words], "block", total)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else OUT)
