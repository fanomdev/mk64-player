"""Generate every app icon from the one vector logo in docs/brand/logo.svg.

The SVG is the single source of truth: it is rendered full-bleed at 1024px and
that image is what the Windows exe, the in-app logo and the Android launcher
icons are all derived from, so the phone icon and the desktop icon are the same
artwork as the logo on the repo page.

Outputs:
  docs/brand/icon-1024.png        master artwork
  assets/app.ico                  Windows exe resource (multi-size)
  assets/icon.bmp                 in-app window logo (256, loaded by SDL)
  android/.../mipmap-*/ic_launcher*.png

Run:  python tools/make_icon.py
"""
import os
import subprocess
import tempfile
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = 1024
EDGE = [
    r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
    r"C:\Program Files\Microsoft\Edge\Application\msedge.exe",
]


def render_logo():
    """Render logo.svg full-bleed on the logo's own gradient, 1024x1024."""
    svg = os.path.join(ROOT, "docs", "brand", "logo.svg").replace("\\", "/")
    html = (
        '<html><body style="margin:0;width:1024px;height:1024px;'
        'background:linear-gradient(#e23c30,#921018)">'
        f'<img src="file:///{svg}" width="1024" height="1024" style="display:block">'
        "</body></html>"
    )
    tmp = tempfile.mkdtemp(prefix="mk64icon")
    page = os.path.join(tmp, "page.html")
    out = os.path.join(tmp, "logo.png")
    with open(page, "w", encoding="utf-8") as f:
        f.write(html)

    edge = next((p for p in EDGE if os.path.exists(p)), None)
    if not edge:
        raise SystemExit("Microsoft Edge not found; needed to rasterise the SVG")
    subprocess.run(
        [edge, "--headless", "--disable-gpu", "--hide-scrollbars",
         "--force-device-scale-factor=1", f"--screenshot={out}",
         "--window-size=1024,1024", "file:///" + page.replace("\\", "/")],
        check=True, timeout=120,
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )
    img = Image.open(out).convert("RGB").resize((S, S), Image.LANCZOS)
    return img


def main():
    m = render_logo()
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

    mip = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
    base = os.path.join(ROOT, "android", "project", "app", "src", "main", "res")
    for name, size in mip.items():
        sq = m.resize((size, size), Image.LANCZOS).convert("RGBA")
        folder = os.path.join(base, "mipmap-" + name)
        os.makedirs(folder, exist_ok=True)
        sq.save(os.path.join(folder, "ic_launcher.png"))

        # Round variant: same artwork, circular crop for launchers that ask for it.
        mask = Image.new("L", (size * 4, size * 4), 0)
        from PIL import ImageDraw
        ImageDraw.Draw(mask).ellipse([0, 0, size * 4 - 1, size * 4 - 1], fill=255)
        mask = mask.resize((size, size), Image.LANCZOS)
        rnd = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        rnd.paste(sq, (0, 0), mask)
        rnd.save(os.path.join(folder, "ic_launcher_round.png"))
        print("mipmap-%s %dpx" % (name, size))
    print("icon written from docs/brand/logo.svg")


if __name__ == "__main__":
    main()
