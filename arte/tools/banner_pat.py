"""Plugin Auto Translator banner (1280x208), adapted like the other mods' banners
(FAI banner: wide scene of the followers, mod name on the right in the pixel lettering).

Source: the cover scene without the title (capa_pat.load_scene, with the bubble runes). The band keeps
the followers; the left side is darkened and carries the name in two lines.
Usage: python banner_pat.py   (writes nexus/banner/banner_pat.png and docs/images/banner_pat.png)
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT_ARTE = os.path.join(REPO, "arte", "nexus", "banner", "banner_pat.png")
OUT_DOCS = os.path.join(REPO, "docs", "images", "banner_pat.png")
FAE_EDIT = os.path.join(HERE, "..", "..", "..", "FollowerAutoEquip", "nexus", "imagens", "tools-edicao")  # sibling mod folder
MCM_TOOLS = os.path.join(HERE, "..", "..", "..", "MCMAutoTranslator", "arte", "tools")  # sibling mod folder
sys.path.insert(0, FAE_EDIT)
sys.path.insert(0, MCM_TOOLS)
sys.path.insert(0, HERE)
import fonte_capa as F  # noqa: E402
import titulo_mcm as T  # noqa: E402
from capa_pat import cap_G, draw_runes, load_scene, trim  # noqa: E402

BW, BH = 1280, 208
CANVA_SCENE = os.path.join(REPO, "arte", "banner_bg_canva.png")  # Canva export, 2560x416
BAND_Y = 258            # band top in the 1280-wide scene (source y ~452 of the 2245-wide Canva image)
# (text, scale, small): the name at 1x pixel grid, the tagline reduced to ~half (the FAE/FAI taglines are small)
NAME_BLOCK = [("PLUGIN AUTO TRANSLATOR", 1, False), ("TRANSLATE ALL PLUGINS", 0.75, True)]
RIGHT_MARGIN = 36       # right margin of the name block (name sits right of the mirrored warrior)
TOP = 12


def main():
    # the scene without the title (same shifted scene as the cover), with the bubble runes
    # scene generated in Canva (2:1, pixel art, right third left empty for the name)
        # 2560x416 export: crop a window around the followers and scale it to the banner (1.25x closer than the full scene, feet kept in frame)
    src = Image.open(CANVA_SCENE).convert("RGB")
    win = src.crop((512, 83, 512 + 2048, 83 + 333))
    band = np.asarray(win.resize((BW, BH), Image.LANCZOS)).astype(float)
    # darken the right side so the name reads
    xs = np.arange(BW)[None, :]
    k = np.clip((xs - 560) / (BW - 560), 0, 1) * 0.9
    band *= (1 - k[..., None])
    img = Image.fromarray(band.astype(np.uint8)).convert("RGBA")

    caps = T.build_caps()
    caps["G"] = cap_G()
    # name in one gold line, tagline below in a smaller cream line (same layout as the FAE/FAI banners)
    y = TOP
    for line, scale, small in NAME_BLOCK:
        t = trim(F.render(line, caps))
        if small:
            t = t.resize((round(t.width * scale), round(t.height * scale)), Image.NEAREST)
            # the tagline is cream, the name is gold (as in the FAE/FAI banners)
            cream = Image.new('RGBA', t.size, (255, 242, 214, 255))
            t = Image.composite(cream, t, t.split()[3].point(lambda a: 255 if a > 0 else 0))
        else:
            t = t.resize((t.width * scale, t.height * scale), Image.NEAREST)
        img.alpha_composite(t, (BW - RIGHT_MARGIN - t.width, y))
        if small:
            ax = BW - RIGHT_MARGIN - t.width + t.width + 10
            ay = y + t.height // 2
            ImageDraw.Draw(img).polygon([(ax, ay - 6), (ax + 9, ay), (ax, ay + 6)], fill=(255, 242, 214, 255))
        y += t.height + 8
    out = img.convert("RGB")
    os.makedirs(os.path.dirname(OUT_ARTE), exist_ok=True)
    os.makedirs(os.path.dirname(OUT_DOCS), exist_ok=True)
    out.save(OUT_ARTE)
    out.save(OUT_DOCS)
    print("ok", out.size, "text block bottom", y)


if __name__ == "__main__":
    main()
