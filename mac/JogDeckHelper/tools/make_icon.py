# Draws the app icon (a dark JogDeck screen with a glowing phosphor bar) and
# writes AppIcon.icns. Needs Pillow; iconutil comes with macOS.
#   python3 tools/make_icon.py <out.icns>
import os, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFilter

def icon(size):
    s = size / 1024
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    # body: the macOS icon grid leaves about 10 % around the shape
    body = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(body)
    d.rounded_rectangle([100 * s, 100 * s, 924 * s, 924 * s], radius=185 * s, fill=(28, 30, 31, 255))
    d.rounded_rectangle([150 * s, 330 * s, 874 * s, 694 * s], radius=48 * s, fill=(3, 16, 14, 255),
                        outline=(52, 56, 58, 255), width=max(1, int(10 * s)))
    shadow = body.split()[3].filter(ImageFilter.GaussianBlur(18 * s)).point(lambda a: a * 0.45)
    im.paste((0, 0, 0, 255), (0, int(14 * s)), shadow)
    im.alpha_composite(body)
    glow = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    ImageDraw.Draw(glow).rounded_rectangle([230 * s, 420 * s, 590 * s, 470 * s], radius=10 * s, fill=(76, 245, 207, 200))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(26 * s)))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([230 * s, 420 * s, 590 * s, 470 * s], radius=10 * s, fill=(76, 245, 207, 255))
    for i, w in enumerate((420, 300)):
        y = 530 + i * 70
        d.rounded_rectangle([230 * s, y * s, (230 + w) * s, (y + 26) * s], radius=8 * s, fill=(20, 80, 68, 255))
    return im

out = os.path.abspath(sys.argv[1])
tmp = tempfile.mkdtemp()
iconset = os.path.join(tmp, "AppIcon.iconset")
os.mkdir(iconset)
for base in (16, 32, 128, 256, 512):
    icon(base).save(os.path.join(iconset, f"icon_{base}x{base}.png"))
    icon(base * 2).save(os.path.join(iconset, f"icon_{base}x{base}@2x.png"))
subprocess.run(["iconutil", "-c", "icns", iconset, "-o", out], check=True)
