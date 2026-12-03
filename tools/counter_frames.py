"""The "bunny at the counter" scene for shops (restaurants, guesthouses):
assets/counter.png is the counter seen from the front (plant, bell, cup) on
flat blue; the bunny is the same waving upper body as in the van
(tools/car_frames.py), sitting behind the counter. Makes the 4 frames and
returns where the cup and the bell are, for the steam and the bell's ding."""
import os
from PIL import Image

from walk_frames import _keyed
from car_frames import bunny_frames

COUNTER_W = 140      # counter width on screen, px
BUNNY_SCALE = 0.16   # bunny sheet px -> screen px
# Sheet px of the counter: top surface edge (y), cup rim centre, bell top.
TOP_Y = 437
CUP = (1356, 372)
BELL = (288, 376)
SINK = 30            # the bunny's flat bottom goes this far (sheet px) below the top


def frames():
    """(4 frames on one canvas, cup (x, y), bell (x, y)) in canvas px."""
    sheet = _keyed('counter.png')
    bb = sheet.getbbox()
    counter = sheet.crop(bb)
    s = COUNTER_W / counter.width
    counter = counter.resize((COUNTER_W, round(counter.height * s)), Image.LANCZOS)
    at = lambda p: ((p[0] - bb[0]) * s, (p[1] - bb[1]) * s)
    bunnies = bunny_frames(BUNNY_SCALE)
    bh = bunnies[0][0].height
    bottom = (TOP_Y + SINK - bb[1]) * s     # bunny bottom in counter px
    lift = max(0, round(bh - bottom))       # room above the counter for the bunny
    w, h = COUNTER_W, counter.height + lift
    out = []
    for c, ax in bunnies:
        f = Image.new('RGBA', (w, h), (0, 0, 0, 0))
        f.paste(c, (round(w / 2 - ax), round(lift + bottom - bh)), c)
        f.paste(counter, (0, lift), counter)  # the counter hides the bunny's bottom
        out.append(f)
    cup, bell = at(CUP), at(BELL)
    return out, (cup[0], cup[1] + lift), (bell[0], bell[1] + lift)


if __name__ == '__main__':
    fr, cup, bell = frames()
    print(fr[0].size, cup, bell)
    sp = os.environ.get('PREVIEW')
    if sp:
        strip = Image.new('RGBA', (fr[0].width * 4 + 20, fr[0].height + 10), (255, 255, 255, 255))
        for i, f in enumerate(fr):
            strip.alpha_composite(f, (i * (f.width + 5), 5))
        strip.resize((strip.width * 3, strip.height * 3), Image.NEAREST).save(sp)
