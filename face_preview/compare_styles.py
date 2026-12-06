"""Render three proposed face styles against the existing LVGL preview."""
from math import cos, exp, pi, sin
from pathlib import Path
import re
import sys

from PIL import Image, ImageDraw, ImageFont

SCALE = 2
SIZE = 480
ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "outputs/face-preview/style"
NAMES = ("Turkusowa", "Robot", "Anime", "Pixel art")
FILES = ("1-turkusowa", "2-robot", "3-anime", "4-pixel-art")
COLORS = ("#59dbe7", "#ffc165", "#d5a6ff", "#9ae88a")


def ease(x):
    x = min(1, max(0, x))
    return x * x * (3 - 2 * x)


def phase(frame, start, end):
    return ease((frame-start)/6) * (1-ease((frame-end)/6))


class Canvas:
    """Small vector drawing surface, using cubic Bézier outlines."""
    def __init__(self):
        self.image = Image.new("RGB", (SIZE*SCALE, SIZE*SCALE))
        self.pen = ImageDraw.Draw(self.image)

    def xy(self, pts):
        return [(round(x*SCALE), round(y*SCALE)) for x, y in pts]

    def ellipse(self, x, y, rx, ry, color):
        self.pen.ellipse(self.xy([(x-rx, y-ry), (x+rx, y+ry)]), fill=color)

    def path(self, data, color, move=None, width=None):
        tokens = iter(re.findall(r"[MLCZ]|-?\d+(?:\.\d+)?", data))
        points = []
        def pt():
            return float(next(tokens)), float(next(tokens))
        for kind in tokens:
            if kind in ("M", "L"):
                points.append(pt())
            elif kind == "C":
                start = points[-1]
                a, b, end = pt(), pt(), pt()
                for step in range(1, 21):
                    t = step/20
                    s = 1-t
                    points.append(tuple(s**3*start[i] + 3*s*s*t*a[i] + 3*s*t*t*b[i] + t**3*end[i] for i in (0, 1)))
            elif kind == "Z":
                points.append(points[0])
        if move:
            points = [move(x, y) for x, y in points]
        p = self.xy(points)
        if width is None:
            self.pen.polygon(p, fill=color)
        else:
            self.pen.line(p, fill=color, width=round(width*SCALE), joint="curve")

    def finish(self):
        return self.image.resize((SIZE, SIZE), Image.Resampling.LANCZOS)


def robot(frame, blink, hear, speak, puzzled, sleepy, gaze, talk):
    c = Canvas()
    for side in (-1, 1):
        cx = 240 + 77*side + gaze*11
        cy = 227 + 2*sin(frame/12) + side*8*puzzled - 9*hear
        w = 40 + 3*hear
        h = max(3, (62 + 11*hear - 32*sleepy - 11*speak + 6*side*puzzled)*blink)
        # Recessed gold rim and a bright inset, cut into an upward crescent during speech.
        for grow, col in [(6,"#39230e"), (2,"#b86a21"), (0,"#ffbd50")]:
            box = c.xy([(cx-w-grow, cy-h-grow), (cx+w+grow, cy+h+grow)])
            c.pen.rounded_rectangle(box, radius=round(min(w+grow,h+grow)*.77*SCALE), fill=col)
        if speak and blink>.23:
            c.ellipse(cx, cy+h+33-19*speak-8*talk, w*1.35, 38*speak, "#000000")
    return c.finish()


def anime(frame, blink, hear, speak, puzzled, sleepy, gaze, talk):
    c = Canvas()
    dy = 1.8*sin(frame/14)
    def shift(x,y): return x,y+dy
    def shape(data,col): c.path(data,col,shift)
    # Back hair, side locks, skin and fringe are separately drawn silhouettes.
    shape("M 93 316 C 73 255 66 138 135 97 C 179 52 274 49 321 79 C 381 99 410 173 391 253 C 387 280 394 308 403 325 C 383 325 374 314 363 307 L 371 347 C 348 341 342 331 331 321 C 311 373 163 380 134 326 L 113 348 L 111 314 L 89 333 Z","#302039")
    shape("M 105 297 C 88 235 85 168 126 116 C 156 82 216 63 266 71 C 341 74 385 131 385 202 C 391 253 368 294 383 315 L 348 290 L 350 321 C 306 339 160 343 132 312 L 117 325 L 123 287 Z","#55416f")
    shape("M 109 217 C 108 146 176 108 239 112 C 306 109 369 152 372 219 C 389 275 348 340 283 358 C 254 371 230 372 205 364 C 132 345 94 283 109 217 Z","#edb39c")
    shape("M 113 216 C 114 151 176 114 240 117 C 310 114 366 160 367 217 C 379 272 343 329 280 350 C 245 363 222 362 202 354 C 141 337 103 279 113 216 Z","#ffe3ca")
    for side in (-1,1):
        cx=240+side*64
        cy=236+dy+(side*puzzled*3)
        opening=max(.035,blink*(1-.63*sleepy+.07*hear-.12*speak))
        def eye(x,y): return cx+x*side,cy+y*opening
        if opening>.13:
            c.path("M -36 2 C -27 -36 21 -49 41 -18 C 48 10 34 39 5 41 C -20 42 -35 24 -36 2 Z","#fffbfa",eye)
            ix=cx+gaze*5
            c.ellipse(ix,cy+3*opening,24.5,35*opening,"#3d294f")
            c.ellipse(ix,cy+8*opening,21,28*opening,"#7750a6")
            c.ellipse(ix,cy+14*opening,18,19*opening,"#bf8ce0")
            c.ellipse(ix,cy,9.5,19*opening,"#49335f")
            c.ellipse(ix-8,cy-13*opening,8,7.5*opening,"#ffffff")
            c.ellipse(ix+9,cy+12*opening,3.8,4*opening,"#fff4fc")
        c.path("M -37 6 C -33 -25 -4 -43 23 -38 C 36 -37 43 -28 50 -31 L 45 -22 L 53 -23 C 44 -15 43 -13 40 -7 C 30 -39 -16 -37 -37 6 Z","#402638",eye)
        if opening<.38:
            c.path("M -34 3 C -10 -10 17 -12 42 -2","#402638",eye,4)
        def brow(x,y): return cx+side*x,cy+y-53+side*7*puzzled
        c.path("M -25 6 C -10 -1 4 -5 19 -1","#855568",brow,3)
        c.ellipse(cx+side*19,284+dy,17,5,"#f5aba8")
    shape("M 107 234 C 85 169 118 100 172 82 C 221 64 301 62 344 104 C 372 128 382 176 372 229 C 351 209 333 176 323 151 C 324 171 329 187 337 199 C 305 184 279 164 265 138 C 266 157 270 173 280 187 C 250 178 234 164 217 146 C 204 168 180 189 146 202 C 152 188 157 174 158 163 C 145 185 128 210 107 234 Z","#493353")
    shape("M 115 207 C 105 148 144 99 193 86 C 256 69 319 85 347 121 C 363 143 369 170 368 204 C 352 176 337 144 320 134 L 315 146 L 320 175 C 296 161 276 140 259 123 C 255 139 260 155 262 162 C 244 154 229 138 216 127 C 196 150 178 174 158 183 L 166 151 C 145 168 124 196 115 207 Z","#725480")
    shape("M 138 137 C 164 103 199 92 227 91 C 199 99 167 111 142 140 Z","#b099c0")
    shape("M 272 92 C 304 96 326 108 342 130 C 319 109 291 102 278 101 Z","#a38bb1")
    shift_mouth=lambda x,y:(240+x,311+dy+y)
    c.path("M -20 0 C -11 8 10 10 20 0","#9e555d",shift_mouth,3)
    if speak>.05:
        depth=3+(8+15*talk)*speak
        c.path(f"M -18 1 C -7 5 6 6 18 1 C 14 {depth+6} -11 {depth+6} -18 1 Z","#893f56",shift_mouth)
        c.ellipse(240,311+dy+depth*.65,7,depth*.15,"#f59d9f")
    c.ellipse(240,285+dy,2.4,1.5,"#db9c8b")
    return c.finish()


def pixel(frame, blink, hear, speak, puzzled, sleepy, gaze, talk):
    im=Image.new("RGB",(60,60))
    d=ImageDraw.Draw(im)
    oy=round(sin(frame/11))
    def pts(seq): return [(x,y+oy) for x,y in seq]
    def poly(seq,col): d.polygon(pts(seq),fill=col)
    def box(x,y,xx,yy,col): d.rectangle((x,y+oy,xx,yy+oy),fill=col)
    ink="#182d37"; shade="#346652"; mid="#70ae71"; light="#b4e799"; gleam="#e6f4bd"
    # Asymmetric aerial and ears sell the character even when its eyes close.
    box(29,12,30,17,mid); box(31,10,33,12,light); box(34,7,37,10,"#ffc669")
    box(8,24,13,30,shade); box(9,24,11,26,light)
    box(46,24,51,30,shade); box(48,24,50,26,light)
    outline=[(12,21),(15,21),(15,18),(20,18),(20,16),(40,16),(40,18),(45,18),(45,21),(47,21),(47,38),(44,38),(44,41),(39,41),(39,43),(20,43),(20,41),(15,41),(15,38),(12,38)]
    poly(outline,shade)
    poly([(13,22),(17,22),(17,19),(21,19),(21,17),(39,17),(39,19),(44,19),(44,22),(46,22),(46,36),(43,36),(43,39),(38,39),(38,41),(21,41),(21,39),(16,39),(16,36),(13,36)],mid)
    box(17,21,20,22,light); box(21,18,35,19,light); box(22,18,29,18,gleam)
    poly([(16,25),(19,25),(19,23),(42,23),(42,25),(44,25),(44,34),(41,34),(41,36),(19,36),(19,34),(16,34)],ink)
    for side in (-1,1):
        x=30+8*side+round(gaze)
        cy=29+round(puzzled*side)
        h=max(1,round((3+hear-2*sleepy)*blink))
        box(x-2,cy-h,x+2,cy+h,light)
        if h>1: box(x-2,cy-h,x-1,cy-h+1,gleam)
    box(28,32,31,32,"#91ce8b")
    if speak>.4: box(29,33,30,33+round(talk*2),"#91ce8b")
    box(18,37,21,37,"#f4bd76"); box(39,37,42,37,"#f4bd76")
    return im.resize((480,480),Image.Resampling.NEAREST)


def options(frame, raw):
    hear=phase(frame,30,60); speak=phase(frame,60,105)
    puzzled=phase(frame,105,145); sleepy=phase(frame,145,175)
    blink=1-ease((frame-73)/2)*(1-ease((frame-76)/4))
    gaze=phase(frame,108,151)*.95-phase(frame,19,41)*.55
    talk=(1+sin(frame*.74)*.7+sin(frame*.24)*.3)/2
    args=(frame,blink,hear,speak,puzzled,sleepy,gaze,talk)
    with Image.open(raw/f"frame-{frame:03}.ppm") as current:
        return [current.convert("RGB"),robot(*args),anime(*args),pixel(*args)]


def grid(images, edge):
    pad=16; label_height=44
    board=Image.new("RGB",(edge*2+pad*3,(edge+label_height)*2+pad*3),"#15191e")
    d=ImageDraw.Draw(board)
    font=ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial Bold.ttf",22)
    mask=Image.new("L",(edge,edge))
    ImageDraw.Draw(mask).ellipse((0,0,edge-1,edge-1),fill=255)
    for i,im in enumerate(images):
        x=pad+(i%2)*(edge+pad); y=pad+(i//2)*(edge+pad+label_height)
        board.paste(im.resize((edge,edge),Image.Resampling.LANCZOS),(x,y),mask)
        d.text((x+edge/2,y+edge+8),f"{i+1}   {NAMES[i]}",anchor="mt",font=font,fill=COLORS[i])
    return board


if __name__=="__main__":
    raw=Path(sys.argv[1])
    OUT.mkdir(exist_ok=True,parents=True)
    still=options(12,raw)
    grid(still,330).save(OUT/"porownanie.png")
    styles=[[] for _ in NAMES]; overview=[]
    for frame in range(0,210,2):
        images=options(frame,raw)
        overview.append(grid(images,230).quantize(colors=200))
        for frames,im in zip(styles,images): frames.append(im.quantize(colors=128))
    durations=[round((i+1)*6.6)*10-round(i*6.6)*10 for i in range(len(overview))]
    for frames,name in zip([overview,*styles],["wszystkie",*FILES]):
        frames[0].save(OUT/(name+".gif"),save_all=True,append_images=frames[1:],duration=durations,loop=0,disposal=1,optimize=False)
