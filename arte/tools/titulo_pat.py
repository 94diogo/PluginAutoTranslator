"""Title "PLUGIN AUTO TRANSLATOR" in the same pixel lettering as the MCM title (titulo_mcm.py).
Letters from the MCM/FAE title; G is drawn here (same stem 6, bar 3, cap 33 as the other capitals).
Usage: python titulo_pat.py out.png
"""
import os, sys
from PIL import Image

MCM_TOOLS = r"C:\Users\diogo\Claude\Skyrim\Mods\MCMAutoTranslator\arte\tools"
sys.path.insert(0, MCM_TOOLS)
import titulo_mcm as T  # noqa: E402
import fonte_capa as F  # noqa: E402

CAP = F.CAP


def cap_G():
    w = 21
    m = T.blank(w)
    F._ring(m, 0, 0, w - 1, CAP - 1)
    mid = CAP // 2
    m[9:mid, w - 6:w] = False           # open the right side above the bar
    F._rect(m, w // 2, mid - 1, w - 1, mid + 1)   # bar
    F._rect(m, w - 6, mid - 1, w - 1, CAP - 9)    # right stub down to the bottom curve
    F._bevel(m, 0, 0, w - 1, CAP - 1)
    return m


def build_caps():
    C = T.build_caps()
    C["G"] = cap_G()
    return C


def title(text="PLUGIN AUTO TRANSLATOR"):
    return F.render(text, build_caps())


if __name__ == "__main__":
    t = title()
    t.resize((t.width * 3, t.height * 3), Image.NEAREST).save(sys.argv[1])
    print(t.size)
