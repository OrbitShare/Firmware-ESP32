"""The "bunny in the van" scene (env cyd-car): assets/car_body.png is the van
(side view, a big open side window, no wheels) and one wheel,
assets/car_bunny.png the bunny's upper body facing the viewer, waving
(4 frames), both on flat blue. Makes the 4 van frames (van + bunny leaning
out of the window) and 4 turned wheels."""
import os
from PIL import Image

from walk_frames import _keyed, _runs

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

CAR_W = 116          # van width on screen, px
BUNNY_SCALE = 0.15   # bunny sheet px -> screen px
# Sheet px of the van: the open window's middle (x) and its sill (y).
WINDOW = (470, 553)
SINK = 4             # the bunny's flat bottom goes this far below the sill


def parts():
    body = _keyed('car_body.png')
    (vx0, vx1), (wx0, wx1) = _runs(body)
    van = body.crop((vx0, 0, vx1, body.height))
    wheel = body.crop((wx0, 0, wx1, body.height))
    van_bb, wheel_bb = van.getbbox(), wheel.getbbox()
    s = CAR_W / (van_bb[2] - van_bb[0])
    hole = ((WINDOW[0] - vx0 - van_bb[0]) * s, (WINDOW[1] - van_bb[1]) * s)
    van = van.crop(van_bb)
    van = van.resize((CAR_W, round(van.height * s)), Image.LANCZOS)
    wheel = wheel.crop(wheel_bb)
    wd = round(wheel.width * s)
    wheel = wheel.resize((wd, wd), Image.LANCZOS)
    # Wheel arch centres: the two gaps along the van's bottom row.
    a = van.getchannel('A')
    y = van.height - 2
    gaps, start = [], None
    for x in range(van.width):
        hole_px = a.getpixel((x, y)) < 128
        if hole_px and start is None:
            start = x
        elif not hole_px and start is not None:
            gaps.append((start, x))
            start = None
    arches = [(g0 + g1) / 2 for g0, g1 in gaps if 0 < g0 and g1 - g0 > 8]

    return van, hole, wheel, arches


def bunny_frames(scale):
    """The 4 waving upper-body frames scaled by `scale`, each with the x of
    its body centre (middle of the flat bottom edge, same in every frame)."""
    sheet = _keyed('car_bunny.png')
    bunnies = [sheet.crop((x0, 0, x1, sheet.height)) for x0, x1 in _runs(sheet)]
    top = min(b.getbbox()[1] for b in bunnies)
    bottom = max(b.getbbox()[3] for b in bunnies)
    h = round((bottom - top) * scale)
    out = []
    for b in bunnies:
        al = b.getchannel('A')
        xs = [x for x in range(b.width) if al.getpixel((x, bottom - 3)) > 128]
        mid = (xs[0] + xs[-1]) / 2
        c = b.crop((0, top, b.width, bottom))
        out.append((c.resize((round(c.width * scale), h), Image.LANCZOS), mid * scale))
    return out


def frames():
    """(4 van+bunny frames on one canvas, 4 wheel frames, wheel centres
    (x, y) in the van canvas)."""
    van, hole, wheel, arches = parts()
    scaled = bunny_frames(BUNNY_SCALE)
    bh = scaled[0][0].height
    # Canvas: room above the van for the bunny, flag included.
    by = round(hole[1] + SINK - bh)            # bunny top relative to van top
    lift = max(0, -by)
    left = max(0, max(round(-(hole[0] - ax)) for _, ax in scaled))
    right = max(round(hole[0] - ax) + c.width for c, ax in scaled)
    w = max(van.width + left, right + left)
    h = van.height + lift + wheel.height // 2
    out = []
    for c, ax in scaled:
        f = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        f.paste(van, (left, lift), van)
        # The bunny over the van, leaning out of the window: its flat
        # bottom goes behind the van body below the sill.
        f.paste(c, (left + round(hole[0] - ax), lift + by), c)
        sill = round(hole[1]) - 1
        below = van.crop((0, sill, van.width, van.height))
        f.paste(below, (left, lift + sill), below)
        out.append(f)
    wheels = [wheel.rotate(-a, Image.BICUBIC) for a in (0, 22.5, 45, 67.5)]
    centres = [(left + ax, lift + van.height - wheel.height * 0.18) for ax in arches]
    return out, wheels, centres


if __name__ == '__main__':
    cars, wheels, centres = frames()
    print(cars[0].size, wheels[0].size, centres)
    sp = os.environ.get('PREVIEW')
    if sp:
        strip = Image.new('RGBA', (cars[0].width * 4 + 20, cars[0].height + 10), (255, 255, 255, 255))
        for i, (c, wh) in enumerate(zip(cars, wheels)):
            f = c.copy()
            for cx, cy in centres:
                f.paste(wh, (round(cx - wh.width / 2), round(cy - wh.height / 2)), wh)
            strip.alpha_composite(f, (i * (c.width + 5), 5))
        strip.resize((strip.width * 3, strip.height * 3), Image.NEAREST).save(sp)
