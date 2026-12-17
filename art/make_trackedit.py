#!/usr/bin/env python3
"""Draw ports/baglama/art/trackedit.png: the 64x64 Track Edit icon (round, tile colours, white right arrow)
for Plugin Skins/browser_images/trackedit.png. Pillow only. Run: python ports/baglama/art/make_trackedit.py"""
import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
S = 256  # draw at 4x then downsample to 64

def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))

img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
px = img.load()
stops = [(0.0, (255, 222, 120)), (0.22, (255, 170, 45)), (0.5, (240, 112, 5)), (0.78, (204, 84, 2)), (1.0, (122, 44, 4))]
cx = cy = S / 2
for y in range(S):
    for x in range(S):
        d = math.hypot(x - cx, y - cy) / (S / 2 - 6)
        if d > 1.0:
            continue
        col = stops[-1][1]
        for i in range(1, len(stops)):
            if d <= stops[i][0]:
                t = (d - stops[i-1][0]) / (stops[i][0] - stops[i-1][0])
                col = lerp(stops[i-1][1], stops[i][1], t); break
        # subtle rings
        ring = math.sin(d * 22.0) * 7 * (0.3 + 0.7 * d)
        col = tuple(max(0, min(255, int(c + ring))) for c in col)
        px[x, y] = (col[0], col[1], col[2], 255)

d = ImageDraw.Draw(img)
# navy bottom band clipped to the circle
band = Image.new("RGBA", (S, S), (0, 0, 0, 0))
bd = ImageDraw.Draw(band)
bd.rectangle([40, 196, 216, 220], fill=(12, 20, 80, 255))
bd.rectangle([46, 200, 210, 204], fill=(60, 86, 200, 140))
img.alpha_composite(band)

# white arrow pointing right, 25 px long / 5 px stroke at 64 px scale -> x4 here
arrow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ad = ImageDraw.Draw(arrow)
w = 20
pts = [(88, 122), (168, 122)]
ad.line(pts, fill=(255, 255, 255, 255), width=w)
ad.line([(140, 92), (170, 122), (140, 152)], fill=(255, 255, 255, 255), width=w, joint="curve")
for p in [(88, 122), (168, 122), (140, 92), (140, 152)]:
    ad.ellipse([p[0]-w/2, p[1]-w/2, p[0]+w/2, p[1]+w/2], fill=(255, 255, 255, 255))
# soft dark glow behind the arrow so it reads on the bright plate
glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
gd = ImageDraw.Draw(glow)
gd.line(pts, fill=(40, 15, 0, 200), width=w + 12)
gd.line([(140, 92), (170, 122), (140, 152)], fill=(40, 15, 0, 200), width=w + 12)
glow = glow.filter(ImageFilter.GaussianBlur(5))
img.alpha_composite(glow)
img.alpha_composite(arrow)

# circular mask (transparent outside), small anti-aliased rim
mask = Image.new("L", (S, S), 0)
ImageDraw.Draw(mask).ellipse([0, 0, S - 1, S - 1], fill=255)
img.putalpha(mask)

# dark rim + soft highlight
rim = Image.new("RGBA", (S, S), (0, 0, 0, 0))
ImageDraw.Draw(rim).ellipse([2, 2, S - 3, S - 3], outline=(50, 18, 0, 255), width=8)
ImageDraw.Draw(rim).ellipse([10, 10, S - 11, S - 11], outline=(255, 220, 150, 70), width=3)
rim.putalpha(Image.composite(rim.split()[3], Image.new("L", (S, S), 0), mask))
img.alpha_composite(rim)

out = img.resize((64, 64), Image.LANCZOS)
out.save(HERE / "trackedit.png")
print("wrote", HERE / "trackedit.png")
