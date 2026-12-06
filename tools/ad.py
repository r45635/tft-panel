#!/usr/bin/env python3
"""TFT Panel vertical ad (1080x1920, 30 fps, ~27 s), short-video style: a hook on the photo of
the panel at home, one beat per feature, an end card with the install link.

    tools/showcase.py --port ... --host ... --frames <dir>       # the lyric-scroll frames (raw)
    uv run --with pillow==11.0.0 tools/ad.py --frames <dir> [--out docs/media/ad-vertical.mp4]
    # poster for the media kit: ffmpeg -ss 5 -i docs/media/ad-vertical.mp4 -frames:v 1 -vf scale=540:960 docs/media/ad-vertical.jpg

Built from publishable material only: docs/media/in-use.jpg (the home photo, its screen blurred)
and the showcase pictures in docs/images (invented song, lyrics, zones, cover). Silent on purpose:
music is added in the app from its licensed library, never baked in here.
"""
import argparse
import math
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("--frames", required=True, help="raw lyric frames f000..f024.png from tools/showcase.py --frames")
ap.add_argument("--out", default=os.path.join(repo, "docs/media/ad-vertical.mp4"))
args = ap.parse_args()
frames_dir, out = args.frames, args.out
os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
sys.path.insert(0, os.path.join(repo, "tools"))
import promo  # noqa: E402  (background, device frame)

W, H, FPS = 1080, 1920, 30
BOLD = os.path.join(repo, "assets/fonts/NotoSans-600.ttf")
REG = os.path.join(repo, "assets/fonts/NotoSans-400.ttf")
WHITE, SOFT, ACCENT = (246, 244, 240), (196, 190, 200), (109, 181, 109)
IMG = lambda n: Image.open(os.path.join(repo, "docs/images", n)).convert("RGB")
CX = 520          # a little left of centre: TikTok's buttons sit on the right edge
DEV_Y = 1060      # device centre
CAP_Y = 250       # caption top


def f(path, size):
    return ImageFont.truetype(path, size)


def ease(t):
    t = max(0.0, min(1.0, t))
    return 1 - (1 - t) ** 3


BG = promo.background(W, H).convert("RGBA")


def dev(screen):
    return promo.device(screen, scale=1.1)


def caption(canvas, t, title, sub, accent_word=None, top=CAP_Y):
    """Title (bold, white, the accent word green) and a soft sub line, sliding up as they appear."""
    d = ImageDraw.Draw(canvas)
    ft, fs = f(BOLD, 88), f(REG, 44)
    y = top
    for i, line in enumerate(title.split("\n")):
        a = ease((t - 0.08 * i) / 0.35)
        if a <= 0:
            continue
        layer = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
        ld = ImageDraw.Draw(layer)
        x = 70
        off = int((1 - a) * 40)
        for word in line.split(" "):
            col = ACCENT if accent_word and word.strip(".,!") == accent_word.strip(".,!") else WHITE
            ld.text((x, y + off), word, font=ft, fill=col + (int(255 * a),))
            x += ld.textlength(word + " ", font=ft)
        canvas.alpha_composite(layer)
        y += 106
    a = ease((t - 0.3) / 0.4)
    if sub and a > 0:
        layer = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
        ld = ImageDraw.Draw(layer)
        yy = y + 18 + int((1 - a) * 30)
        for line in promo.wrap(d, sub, fs, 900):
            ld.text((72, yy), line, font=fs, fill=SOFT + (int(255 * a),))
            yy += 58
        canvas.alpha_composite(layer)


def put_device(canvas, img, t, drift=True):
    a = ease(t / 0.4)
    y = DEV_Y - img.height // 2 + int((1 - a) * 120) - (int(t * 8) if drift else 0)
    x = CX - img.width // 2
    if a < 1:
        faded = img.copy()
        faded.putalpha(faded.getchannel("A").point(lambda v: int(v * a)))
        canvas.alpha_composite(faded, (x, y))
    else:
        canvas.alpha_composite(img, (x, y))


WM = Image.open(os.path.join(repo, "assets/brand/wordmark-on-dark.png")).convert("RGBA")
WM_SMALL = WM.resize((int(WM.width * 0.42), int(WM.height * 0.42)), Image.LANCZOS)


def watermark(canvas):
    canvas.alpha_composite(WM_SMALL, (70, 1500))


# ---- scenes: (seconds, draw(canvas, t)) --------------------------------------------------------

photo = Image.open(os.path.join(repo, "docs/media/in-use.jpg")).convert("RGB")
top_shade = Image.new("RGBA", (W, H), (0, 0, 0, 0))
sd = ImageDraw.Draw(top_shade)
for yy in range(0, 820):
    sd.line([(0, yy), (W, yy)], fill=(8, 6, 12, int(235 * (1 - yy / 820) ** 1.2)))
bottom_shade = Image.new("RGBA", (W, H), (0, 0, 0, 0))
bd = ImageDraw.Draw(bottom_shade)
for yy in range(950, H):   # under the hook's caption, which sits on the dark rack, below the panel
    bd.line([(0, yy), (W, yy)], fill=(8, 6, 12, int(215 * min(1, (yy - 950) / 250))))


def s_hook(c, t):
    z = 1.0 + 0.35 * ease(t / 3.2)              # slow push in towards the panel on the rack
    fx, fy = 588, 470
    cw, ch = W / z, H / z
    x0 = min(max(fx - cw * (fx / W), 0), W - cw)
    y0 = min(max(fy - ch * 0.42, 0), H - ch)
    frame = photo.crop((int(x0), int(y0), int(x0 + cw), int(y0 + ch))).resize((W, H), Image.LANCZOS)
    c.paste(frame.convert("RGBA"), (0, 0))
    c.alpha_composite(bottom_shade)
    caption(c, t - 0.1, "A remote screen\nof its own, next\nto your hi-fi.", None, "hi-fi.", top=1130)


def question(text, accent=None):
    """The opening questions: one big line on the dark background, popping in."""
    def draw(c, t):
        c.alpha_composite(BG)
        a = ease(t / 0.3)
        ft = f(BOLD, 132)
        layer = Image.new("RGBA", c.size, (0, 0, 0, 0))
        ld = ImageDraw.Draw(layer)
        x = 70
        y = 760 + int((1 - a) * 60)
        for word in text.split(" "):
            col = ACCENT if accent and word.strip("?.,!") == accent else WHITE
            ld.text((x, y), word, font=ft, fill=col + (int(255 * a),))
            x += ld.textlength(word + " ", font=ft)
        c.alpha_composite(layer)
    return draw


def badge(c, t, text, y):
    """Who it is for, said first: a green pill above the title."""
    a = ease(t / 0.35)
    if a <= 0:
        return
    layer = Image.new("RGBA", c.size, (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    ft = f(BOLD, 40)
    w = int(ld.textlength(text, font=ft)) + 56
    y += int((1 - a) * 20)
    ld.rounded_rectangle((70, y, 70 + w, y + 70), radius=35, fill=(59, 122, 59, int(240 * a)))
    ld.text((98, y + 9), text, font=ft, fill=WHITE + (int(255 * a),))
    c.alpha_composite(layer)


lyric_dev = [dev(Image.open(os.path.join(frames_dir, f"f{i:03d}.png")).convert("RGB")) for i in range(25)]
# Frame timing like tools/animate.sh, a little faster: still, 11 slide steps, still, ..., cover.
seq = [(0, 0.9)] + [(i, 0.04) for i in range(1, 12)] + [(11, 0.5), (12, 0.6)] + \
      [(i, 0.04) for i in range(13, 24)] + [(23, 0.5), (24, 1.1)]
seq_t = []
acc = 0
for i, dt in seq:
    seq_t.append((acc, i))
    acc += dt
LYRICS_LEN = acc


def s_lyrics(c, t):
    c.alpha_composite(BG)
    idx = [i for st, i in seq_t if st <= t][-1]
    put_device(c, lyric_dev[idx], t, drift=False)
    caption(c, t, "What's playing,\nat a glance.", "The song, the cover, the lyrics in time.", "glance.")
    watermark(c)


def still(screen, title, sub, accent):
    img = dev(IMG(screen))

    def draw(c, t):
        c.alpha_composite(BG)
        put_device(c, img, t)
        caption(c, t, title, sub, accent)
        watermark(c)
    return draw



def s_end(c, t):
    c.alpha_composite(BG)
    d = ImageDraw.Draw(c)
    a = ease(t / 0.5)
    s = 1.15 * (0.7 + 0.3 * a)                     # the wordmark (icon + name) pops in
    wm = WM.resize((int(WM.width * s), int(WM.height * s)), Image.LANCZOS)
    wm.putalpha(wm.getchannel("A").point(lambda v: int(v * a)))
    c.alpha_composite(wm, (CX - wm.width // 2, 470 - wm.height // 2))
    lines = [("Open-source firmware", WHITE, BOLD, 56, 0.7),
             ("for 7\" ESP32 touch screens.", WHITE, BOLD, 56, 0.8),
             ("No app. No computer left running.", SOFT, REG, 42, 1.1),
             ("For a Roon server at home:", ACCENT, BOLD, 42, 1.2),
             ("it finds it by itself.", SOFT, REG, 42, 1.3)]
    y = 720
    for text, col, fnt, size, start in lines:
        aa = ease((t - start) / 0.4)
        if aa > 0:
            ft = f(fnt, size)
            layer = Image.new("RGBA", c.size, (0, 0, 0, 0))
            ImageDraw.Draw(layer).text((CX - d.textlength(text, font=ft) / 2, y + int((1 - aa) * 25)), text,
                                       font=ft, fill=col + (int(255 * aa),))
            c.alpha_composite(layer)
        y += size + 26
    ab = ease((t - 1.7) / 0.4)
    if ab > 0:
        pulse = 1 + 0.03 * math.sin(max(0, t - 2.1) * 5)
        bw, bh = int(640 * pulse), int(110 * pulse)
        layer = Image.new("RGBA", c.size, (0, 0, 0, 0))
        ld = ImageDraw.Draw(layer)
        x0, y0 = CX - bw // 2, 1270 - bh // 2
        ld.rounded_rectangle((x0, y0, x0 + bw, y0 + bh), radius=bh // 2, fill=(59, 122, 59, int(255 * ab)))
        ft = f(BOLD, 46)
        txt = "Install it from your browser"
        ld.text((CX - ld.textlength(txt, font=ft) / 2, 1270 - 32), txt, font=ft, fill=WHITE + (int(255 * ab),))
        fu = f(REG, 38)
        url = "r45635.github.io/tft-panel"
        ld.text((CX - ld.textlength(url, font=fu) / 2, 1360), url, font=fu, fill=ACCENT + (int(255 * ab),))
        fn = f(REG, 26)
        for i, note in enumerate(("Roon is a trademark of Roon Labs.",
                                  "TFT Panel is an independent project, not affiliated with Roon Labs.")):
            ld.text((CX - ld.textlength(note, font=fn) / 2, 1440 + i * 36), note, font=fn,
                    fill=(150, 146, 156, int(255 * ab)))
        c.alpha_composite(layer)


SCENES = [
    (1.4, question("Audiophile?", "Audiophile")),
    (1.5, question("Using Roon?", "Roon")),
    (3.2, s_hook),
    (2.8, still("idle-clock.png", "...or on your\nnightstand.", "A clock in the dark, the weather, the headlines.", "nightstand.")),
    (LYRICS_LEN, s_lyrics),
    (2.6, still("controls.png", "Control it\nfrom the couch.", "Play, skip, volume: one tap.", "couch.")),
    (2.6, still("zones.png", "Every room.", "Follow a zone, group speakers, move the music.", "room.")),
    (2.6, still("sleep-timer.png", "Fall asleep\nto music.", "Turn the ring: it pauses for you.", "asleep")),
    (2.6, still("wake-up.png", "Wake up\nto it too.", "The volume rises gently, the screen like a sunrise.", "Wake")),
    (4.8, s_end),
]

XFADE = 7   # frames of crossfade into each scene
cmd = ["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{W}x{H}",
       "-r", str(FPS), "-i", "-", "-f", "lavfi", "-i", "anullsrc=r=44100:cl=stereo", "-shortest",
       "-c:v", "libx264", "-preset", "slow", "-crf", "18", "-pix_fmt", "yuv420p", "-c:a", "aac",
       "-movflags", "+faststart", out]
ff = subprocess.Popen(cmd, stdin=subprocess.PIPE)
prev = None
total = 0
for dur, draw in SCENES:
    n = int(round(dur * FPS))
    for k in range(n):
        c = Image.new("RGBA", (W, H), (0, 0, 0, 255))
        draw(c, k / FPS)
        frame = c.convert("RGB")
        if prev is not None and k < XFADE:
            frame = Image.blend(prev, frame, (k + 1) / (XFADE + 1))
        ff.stdin.write(frame.tobytes())
        last = frame
        total += 1
    prev = last
ff.stdin.close()
ff.wait()
print(f"{out}: {total} frames, {total / FPS:.1f} s")
