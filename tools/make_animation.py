"""Draws docs/images/how_to_use.gif: move, click and scroll with the Elyssa air mouse.
Run from the project folder:  python tools/make_animation.py   (needs Pillow)"""
import math
import os

from PIL import Image, ImageDraw, ImageFont

W, H, N = 720, 405, 36            # size, frames per step


def font(size, bold=False):
    for name in (("arialbd.ttf" if bold else "arial.ttf"), "DejaVuSans.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


TITLE, TEXT, SMALL = font(26, True), font(18), font(13, True)
BG, FG, BOARD, GOLD, BLUE = "#14181d", "#e6edf3", "#1f7a4d", "#d9a441", "#58a6ff"


def board(angle=0.0, boot=False, finger=None):
    """Elyssa seen from above, antenna up. finger = position 0..6 on the pads."""
    im = Image.new("RGBA", (260, 260), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((80, 20, 180, 240), 10, fill=BOARD)
    d.line([(95, 40), (105, 40), (105, 28), (118, 28), (118, 40), (131, 40), (131, 28),
            (144, 28), (144, 40), (164, 40)], fill=GOLD, width=3)          # antenna
    d.rectangle((108, 75, 152, 119), fill="#222")                          # ESP32-S3
    d.rectangle((110, 222, 150, 246), fill="#aab")                         # USB-C
    d.ellipse((150, 195, 170, 215), fill="#ff6b6b" if boot else "#ddd")    # BOOT
    d.text((140, 180), "BOOT", font=SMALL, fill=FG)
    for i in range(7):                                                     # IO0..IO6
        y = 65 + i * 22
        near = finger is not None and abs(finger - i) < 0.8
        d.ellipse((83, y - 6, 95, y + 6), fill="#d2a8ff" if near else GOLD)
        d.text((48, y - 7), "IO%d" % i, font=SMALL, fill=FG)
    if finger is not None:
        y = 65 + finger * 22
        d.ellipse((66, y - 14, 98, y + 14), fill=(240, 190, 160, 210))
    return im.rotate(angle, resample=Image.BICUBIC, center=(130, 130))


def screen(d, cursor, scroll=0, selected=False):
    d.rounded_rectangle((360, 90, 690, 330), 12, outline="#8b949e", width=3)
    for i in range(14):
        y = 108 + i * 26 - scroll
        if 98 < y < 318:
            d.rectangle((380, y, 380 + 110 + (i * 47) % 150, y + 9), fill="#30363d")
    d.rounded_rectangle((560, 270, 660, 310), 8, fill=BLUE if selected else "#238636")
    d.text((592, 280), "OK", font=TEXT, fill="white")
    x, y = cursor
    d.polygon([(x, y), (x, y + 24), (x + 6, y + 18), (x + 11, y + 28), (x + 16, y + 26),
               (x + 11, y + 16), (x + 19, y + 16)], fill="white", outline="black")


def frame(title, hint, pic, cursor, **kw):
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    d.text((24, 18), title, font=TITLE, fill=FG)
    d.text((24, 54), hint, font=TEXT, fill=BLUE)
    im.paste(pic, (40, 100), pic)
    screen(d, cursor, **kw)
    d.text((24, 372), "Elyssa air mouse  |  Bluetooth LE  |  github.com/moovma", font=TEXT,
           fill="#8b949e")
    return im


frames = []
for i in range(N):                                   # 1: move
    t = 2 * math.pi * i / N
    frames.append(frame("1. Turn your wrist to move",
                        "gyroscope + One Euro filter = smooth arrow",
                        board(angle=-18 * math.sin(t)),
                        (510 + 110 * math.sin(t), 200 - 55 * math.sin(2 * t))))
for i in range(N):                                   # 2: click
    k = min(1.0, i / (N * 0.55))
    k = k * k * (3 - 2 * k)
    press = N * 0.65 < i < N * 0.85
    frames.append(frame("2. Press BOOT to click", "hold it to drag",
                        board(boot=press), (470 + 135 * k, 180 + 105 * k), selected=press))
for i in range(N):                                   # 3: scroll
    k = 0.5 - 0.5 * math.cos(2 * math.pi * i / N)
    frames.append(frame("3. Slide a finger on IO0 - IO6 to scroll",
                        "interpolation between pads = continuous scrolling",
                        board(finger=6 * k), (600, 180), scroll=int(150 * k)))

os.makedirs("docs/images", exist_ok=True)
pal = [f.convert("P", palette=Image.ADAPTIVE, colors=64) for f in frames]
pal[0].save("docs/images/how_to_use.gif", save_all=True, append_images=pal[1:], duration=80,
            loop=0, optimize=True)
frames[N * 2 + 9].save("docs/images/cover.png")      # still picture, e.g. for project pages
