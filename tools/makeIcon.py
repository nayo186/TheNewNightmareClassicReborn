"""Draws the project's icon (src/assets/newNightmare.ico): a flashlight's
circle of light in the dark, with the silhouette of a house on an island in
it. Drawn at 2048 and scaled down to Windows' sizes.

    python tools/makeIcon.py [output folder]   (default: src/assets)

and the Android app's icons (android/app/src/main/res/mipmap-*: the rounded
square for old phones, and the picture for Android's adaptive icons, which
each phone cuts to its own shape).
"""
import math, random, sys
from PIL import Image, ImageDraw, ImageFilter, ImageEnhance

OUT = sys.argv[1] if len(sys.argv) > 1 else 'src/assets'
ANDROID_RES = 'android/app/src/main/res'
N = 2048
C = N // 2
DARK = (9, 8, 12)


def tile():
    """The dark rounded square, a little bluer at the edges"""
    img = Image.new('RGB', (N, N), DARK)
    edge = Image.new('L', (N, N), 0)
    ImageDraw.Draw(edge).ellipse([-300, -300, N + 300, N + 300], fill=255)
    edge = edge.filter(ImageFilter.GaussianBlur(260))
    blue = Image.new('RGB', (N, N), (16, 20, 34))
    return Image.composite(img, blue, edge)


def light(img):
    """The flashlight's circle: soft edge, a warm hot spot a little up-left"""
    r = 760
    ring = Image.new('L', (N, N), 0)
    ImageDraw.Draw(ring).ellipse([C - r, C - r, C + r, C + r], fill=255)
    ring = ring.filter(ImageFilter.GaussianBlur(34))
    import numpy as np
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    hx, hy = C - 90, C - 140
    t = np.clip(1.0 - np.hypot(xx - hx, yy - hy) / (r * 1.15), 0, 1) ** 0.8
    rgb = np.stack([150 + 105 * t, 108 + 132 * t, 58 + 150 * t], axis=-1)
    glow = Image.fromarray(rgb.clip(0, 255).astype(np.uint8), 'RGB')
    # a faint halo outside the circle
    halo = Image.new('L', (N, N), 0)
    ImageDraw.Draw(halo).ellipse([C - r - 40, C - r - 40, C + r + 40, C + r + 40], fill=60)
    halo = halo.filter(ImageFilter.GaussianBlur(90))
    img = Image.composite(Image.new('RGB', (N, N), (120, 90, 50)), img, halo)
    return Image.composite(glow, img, ring)


def house(d, ox, base, s, ink):
    """A gothic house: a tall middle tower with a spire, two wings with
    steep gables, chimneys, a porch. Units: s pixels; base = ground y"""
    def P(pts):
        d.polygon([(ox + x * s, base - y * s) for x, y in pts], fill=ink)

    def R(x0, y0, x1, y1):
        P([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])
    R(-120, 0, 120, 80)                                   # the body
    P([(-132, 78), (-90, 150), (-48, 78)])                # left gable
    P([(40, 78), (90, 160), (136, 78)])                   # right gable
    P([(-56, 78), (0, 118), (56, 78)])                    # middle roof
    R(-34, 60, 34, 220)                                   # the tower
    P([(-44, 218), (0, 250), (44, 218)])                  # its eaves
    P([(-30, 248), (0, 360), (30, 248)])                  # its spire
    R(-2, 355, 2, 392)                                    # the rod
    P([(2, 386), (20, 380), (2, 374)])                    # the vane
    R(-104, 120, -90, 168)                                # chimneys
    R(104, 128, 118, 176)
    R(-150, 0, -112, 52)                                  # low wing left
    P([(-158, 50), (-131, 82), (-104, 50)])
    R(112, 0, 160, 46)                                    # low wing right
    P([(106, 44), (136, 74), (166, 44)])
    R(-28, 0, 28, 34)                                     # porch
    P([(-36, 32), (0, 52), (36, 32)])


def windows(d, ox, base, s, col):
    def W(x, y, w=10, h=20, arch=True):
        x0, y0, x1, y1 = ox + x * s, base - (y + h) * s, ox + (x + w) * s, base - y * s
        d.rectangle([x0, y0 + (w * s / 2 if arch else 0), x1, y1], fill=col)
        if arch:
            d.pieslice([x0, y0, x1, y0 + w * s], 180, 360, fill=col)
    W(-6, 150, 12, 26)         # tower
    W(-96, 34)                 # left wing
    W(-70, 34)
    W(70, 34)
    W(-84, 92, 12, 22)         # left gable
    W(84, 96, 12, 22)          # right gable


def island(d, ink):
    """The rock the house stands on, with a rough edge, across the circle"""
    random.seed(7)
    pts = [(C - 900, N)]
    x = C - 900
    while x < C + 900:
        t = (x - (C - 900)) / 1800
        y = 1640 - 110 * math.sin(math.pi * t) ** 0.7 + random.randint(-14, 14)
        pts.append((x, y))
        x += 36
    pts.append((C + 900, N))
    d.polygon(pts, fill=ink)


def tree(d, x, base, s, ink, depth=7, angle=-90, length=170, width=22):
    if depth == 0 or length < 8:
        return
    x2 = x + math.cos(math.radians(angle)) * length * s / 4
    y2 = base + math.sin(math.radians(angle)) * length * s / 4
    d.line([(x, base), (x2, y2)], fill=ink, width=max(2, int(width * s / 4)))
    random.seed(int(x2 * 7 + y2))
    for da in (-24 - random.randint(0, 14), 20 + random.randint(0, 14)):
        tree(d, x2, y2, s, ink, depth - 1, angle + da, length * 0.72, width * 0.66)


def draw():
    img = light(tile())
    d = ImageDraw.Draw(img)
    island(d, DARK)
    house(d, C + 10, 1600, 3.1, DARK)
    tree(d, C + 610, 1610, 4.0, DARK)
    tree(d, C - 640, 1625, 3.2, DARK, angle=-95)
    windows(d, C + 10, 1600, 3.1, (255, 186, 80))
    return img


big = draw()
mask = Image.new('L', (N, N), 0)
ImageDraw.Draw(mask).rounded_rectangle([0, 0, N - 1, N - 1], 360, fill=255)
big = big.convert('RGBA')
big.putalpha(mask)

sizes = [256, 128, 64, 48, 40, 32, 24, 20, 16]
frames = []
for s in sizes:
    im = big.resize((s, s), Image.LANCZOS)
    if s <= 48:  # small: a bit sharper and with more contrast
        rgb = ImageEnhance.Sharpness(im.convert('RGB')).enhance(1.6 if s > 24 else 2.0)
        rgb = ImageEnhance.Contrast(rgb).enhance(1.15)
        rgb.putalpha(im.split()[3])
        im = rgb
    frames.append(im)
frames[0].save(f'{OUT}/newNightmare.ico', sizes=[(s, s) for s in sizes], append_images=frames[1:])

# Android: each screen density's size (48 dp); the adaptive icon is 108 dp, of
# which the phone shows at most the middle 72 dp: the picture fills the middle
# 80 dp, so no shape shows its square corners
import os
full = draw().convert('RGBA')
for density, scale in (('mdpi', 1), ('hdpi', 1.5), ('xhdpi', 2), ('xxhdpi', 3), ('xxxhdpi', 4)):
    folder = f'{ANDROID_RES}/mipmap-{density}'
    os.makedirs(folder, exist_ok=True)
    big.resize((round(48 * scale), round(48 * scale)), Image.LANCZOS).save(f'{folder}/ic_launcher.png')
    canvas = round(108 * scale)
    inner = round(80 * scale)
    foreground = Image.new('RGBA', (canvas, canvas), (0, 0, 0, 0))
    foreground.paste(full.resize((inner, inner), Image.LANCZOS), ((canvas - inner) // 2, (canvas - inner) // 2))
    foreground.save(f'{folder}/ic_launcher_foreground.png')
