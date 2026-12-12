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
    """Photo of Elyssa, antenna up. finger = position 0..6 on the pads IO0..IO6."""
    photo = Image.open("docs/images/board_top.png").convert("RGBA")
    k = 262 / photo.height
    photo = photo.resize((round(photo.width * k), 262), Image.LANCZOS)
    im = Image.new("RGBA", (300, 270), (0, 0, 0, 0))
    left, top = (300 - photo.width) // 2, 4
    im.paste(photo, (left, top), photo)
    d = ImageDraw.Draw(im)
    s = 262 / 1389                       # original photo pixel -> canvas pixel
    def at(px, py):                      # position measured on the original photo
        return left + px * s, top + py * s
    bx, by = at(105, 898)                                                 # BOOT button
    d.text((bx - 52, by - 7), "BOOT", font=SMALL, fill=FG)
    if boot:
        d.ellipse((bx - 10, by - 10, bx + 10, by + 10), outline="#ff6b6b", width=4)
    x0, y0 = at(640, 301)                                                  # IO0
    x1, y1 = at(640, 605)                                                  # IO6
    d.text((x0 + 36, y0 - 8), "IO0", font=SMALL, fill=FG)
    d.text((x1 + 36, y1 - 8), "IO6", font=SMALL, fill=FG)
    if finger is not None:
        y = y0 + (y1 - y0) * finger / 6
        d.ellipse((x0 - 5, y - 5, x0 + 5, y + 5), fill="#d2a8ff")
        d.ellipse((x0 - 4, y - 13, x0 + 30, y + 13), fill=(240, 190, 160, 200))
    return im.rotate(angle, resample=Image.BICUBIC, center=(150, 135))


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
    im.paste(pic, (20, 92), pic)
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
pal = [f.convert("P", palette=Image.ADAPTIVE, colors=192) for f in frames]
pal[0].save("docs/images/how_to_use.gif", save_all=True, append_images=pal[1:], duration=80,
            loop=0, optimize=True)
frames[N * 2 + 9].save("docs/images/cover.png")      # still picture, e.g. for project pages
