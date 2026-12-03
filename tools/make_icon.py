"""Generate the MK64 Player app icon and every platform variant from one master.

Outputs:
  docs/brand/icon-1024.png        master artwork
  assets/app.ico                  Windows exe resource (multi-size)
  assets/icon.bmp                 in-app window logo (256, loaded by SDL)
  android/.../mipmap-*/ic_launcher*.png

Run:  python tools/make_icon.py
"""
import os
from PIL import Image, ImageDraw, ImageFont

S = 1024
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT_BOLD = "C:/Windows/Fonts/ariblk.ttf"
FONT_SUB = "C:/Windows/Fonts/arialbd.ttf"

RED_TOP = (226, 60, 48)
RED_BOT = (146, 16, 24)
CREAM = (250, 248, 242)
INK = (22, 22, 26)
GOLD = (255, 200, 60)


def font(path, size):
    return ImageFont.truetype(path, size)


def rounded_mask(size, radius):
    m = Image.new("L", (size, size), 0)
    ImageDraw.Draw(m).rounded_rectangle(
        [0, 0, size - 1, size - 1], radius=radius, fill=255
    )
    return m


def gradient():
    g = Image.new("RGB", (S, S))
    d = ImageDraw.Draw(g)
    for y in range(S):
        t = y / (S - 1)
        c = tuple(int(RED_TOP[i] + (RED_BOT[i] - RED_TOP[i]) * t) for i in range(3))
        d.line([(0, y), (S, y)], fill=c)
    return g


def checker_band(img):
    """A black/white racing flag stripe across the top, clipped to the icon."""
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    sq = 62
    y0 = 96
    for r in range(2):
        for c in range(20):
            col = CREAM + (240,) if (r + c) % 2 == 0 else INK + (240,)
            x = c * sq - 100
            d.rectangle([x, y0 + r * sq, x + sq - 1, y0 + r * sq + sq - 1], fill=col)
    layer = layer.rotate(-7, resample=Image.BICUBIC, center=(S / 2, S / 2))
    img.alpha_composite(layer)


def draw_kart(d, cx, cy, scale=1.0):
    """A chunky front-view kart with driver helmet, centred on (cx, cy)."""
    def p(x, y):
        return (cx + x * scale, cy + y * scale)

    # wheels
    for wx in (-190, 190):
        d.rounded_rectangle(
            [p(wx - 46, -40), p(wx + 46, 168)], radius=40, fill=INK
        )
        d.ellipse([p(wx - 26, 26), p(wx + 26, 78)], fill=(120, 124, 134))
        d.ellipse([p(wx - 10, 42), p(wx + 10, 62)], fill=CREAM)

    # body
    d.rounded_rectangle([p(-150, -60), p(150, 120)], radius=36, fill=(222, 52, 42))
    d.rounded_rectangle([p(-150, -60), p(150, 10)], radius=24, fill=(246, 96, 74))
    # gold bumper
    d.rounded_rectangle([p(-176, 84), p(176, 138)], radius=26, fill=GOLD)
    d.rounded_rectangle([p(-176, 84), p(176, 106)], radius=14, fill=(255, 226, 130))
    # side pods
    for sx in (-128, 128):
        d.rounded_rectangle([p(sx - 24, -20), p(sx + 24, 92)], radius=16, fill=CREAM)

    # helmet + visor
    d.ellipse([p(-78, -206), p(78, -50)], fill=CREAM)
    d.ellipse([p(-78, -206), p(78, -50)], outline=INK, width=int(10 * scale))
    d.rounded_rectangle([p(-58, -170), p(58, -104)], radius=30, fill=INK)
    d.rounded_rectangle([p(-58, -160), p(58, -136)], radius=12, fill=(86, 168, 226))
    # helmet stripe
    d.rounded_rectangle([p(-16, -200), p(16, -150)], radius=10, fill=(226, 60, 48))


def draw_text_c(img, cx, y, fnt, text, fill, outline=None, outline_w=0):
    d = ImageDraw.Draw(img)
    w = d.textlength(text, font=fnt)
    x = cx - w / 2
    if outline:
        d.text((x, y), text, font=fnt, fill=outline,
               stroke_width=outline_w, stroke_fill=outline)
    d.text((x, y), text, font=fnt, fill=fill)
    return w


def master():
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    img.paste(gradient(), (0, 0), rounded_mask(S, 214))
    checker_band(img)

    d = ImageDraw.Draw(img)
    # badge
    cx, cy, r = 512, 430, 286
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=INK)
    d.ellipse([cx - r + 26, cy - r + 26, cx + r - 26, cy + r - 26], fill=CREAM)

    draw_kart(d, cx, cy + 24, scale=0.92)

    draw_text_c(img, 512, 726, font(FONT_BOLD, 176), "MK64", CREAM,
                outline=INK, outline_w=14)
    draw_text_c(img, 512, 918, font(FONT_SUB, 66), "PLAYER", GOLD,
                outline=INK, outline_w=8)
    return img


def main():
    m = master()
    brand = os.path.join(ROOT, "docs", "brand")
    assets = os.path.join(ROOT, "assets")
    os.makedirs(brand, exist_ok=True)
    os.makedirs(assets, exist_ok=True)

    m.save(os.path.join(brand, "icon-1024.png"))
    m.save(os.path.join(ROOT, "docs", "icon.png"))

    ico_sizes = [(16, 16), (24, 24), (32, 32), (48, 48), (64, 64),
                 (128, 128), (256, 256)]
    m.resize((256, 256), Image.LANCZOS).save(
        os.path.join(assets, "app.ico"), sizes=ico_sizes)
    m.resize((256, 256), Image.LANCZOS).convert("RGB").save(
        os.path.join(assets, "icon.bmp"))

    mip = {
        "mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192,
    }
    base = os.path.join(ROOT, "android", "project", "app", "src", "main", "res")
    for name, size in mip.items():
        sq = m.resize((size, size), Image.LANCZOS)
        folder = os.path.join(base, "mipmap-" + name)
        os.makedirs(folder, exist_ok=True)
        sq.save(os.path.join(folder, "ic_launcher.png"))
        round_mask = Image.new("L", (size, size), 0)
        ImageDraw.Draw(round_mask).ellipse([0, 0, size - 1, size - 1], fill=255)
        rnd = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        rnd.paste(sq, (0, 0), round_mask)
        rnd.save(os.path.join(folder, "ic_launcher_round.png"))
        print("mipmap-%s %dpx" % (name, size))
    print("icon written")


if __name__ == "__main__":
    main()
