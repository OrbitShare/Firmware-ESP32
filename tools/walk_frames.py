"""Cut the walk-cycle sheet (assets/bunny_walk.png, 6 frames on flat blue)
into RGBA frames on one canvas: feet on one baseline and the body (not the
swinging flag) in the same place, so the walk does not jitter and a mirrored
frame turns on the spot. Also makes the "waving the flag" frames from the
first walk frame by turning its flag about the hand."""
import os
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Frame 1 in sheet pixels: the flag and the top of its pole, and the hand.
FLAG_CUT = [(260, 296), (334, 296), (334, 386), (266, 386), (260, 372)]
FLAG_PIVOT = (258, 386)
# Body centre = left edge of the frame (the backpack) + this many sheet px.
BODY_FROM_LEFT = 70


def _keyed():
    src = Image.open(os.path.join(ROOT, 'assets', 'bunny_walk.png')).convert('RGB')
    w, h = src.size
    px = src.load()
    rgba = Image.new('RGBA', (w, h))
    out = rgba.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y]
            blue = b - max(r, g)  # how far toward the key colour
            if blue > 120:
                out[x, y] = (0, 0, 0, 0)
            elif blue > 40:
                # Edge: partly transparent, blue spill removed.
                a = int(255 * (120 - blue) / 80)
                out[x, y] = (r, g, min(b, max(r, g)), a)
            else:
                out[x, y] = (r, g, b, 255)
    return rgba


def _runs(rgba):
    alpha = rgba.getchannel('A')
    w, h = rgba.size
    cols = [any(alpha.getpixel((x, y)) > 128 for y in range(0, h, 2)) for x in range(w)]
    runs, start = [], None
    for x, c in enumerate(cols + [False]):
        if c and start is None:
            start = x
        elif not c and start is not None:
            if x - start > 40:
                runs.append((start, x))
            start = None
    return runs


def frames(height, wave_angles=(10, 3, -4, -10)):
    """(walk frames, wave frames), all the same size, scaled to `height`."""
    rgba = _keyed()
    runs = _runs(rgba)
    pieces = [rgba.crop((a, 0, b, rgba.height)) for a, b in runs]

    # Waving: frame 1 with its flag turned, cut with frame 1's own box.
    mask = Image.new('L', rgba.size, 0)
    ImageDraw.Draw(mask).polygon(FLAG_CUT, fill=255)
    flag = Image.new('RGBA', rgba.size, (0, 0, 0, 0))
    flag.paste(rgba, (0, 0), mask)
    body = rgba.copy()
    body.paste((0, 0, 0, 0), (0, 0), mask)
    a, b = runs[0]
    waves = []
    for ang in wave_angles:
        im = body.copy()
        im.alpha_composite(flag.rotate(ang, resample=Image.BICUBIC, center=FLAG_PIVOT))
        waves.append(im.crop((a - 30, 0, b + 30, rgba.height)))

    allp = pieces + waves
    boxes = [p.getbbox() for p in allp]
    top = min(bx[1] for bx in boxes)
    bottom = max(bx[3] for bx in boxes)
    # Anchor each piece on its body centre; the canvas is symmetric about it.
    anchors = [bx[0] + BODY_FROM_LEFT for bx in boxes]
    half = max(max(ax - bx[0], bx[2] - ax) for ax, bx in zip(anchors, boxes))
    width = 2 * half
    canvas_h = bottom - top
    scale = height / canvas_h
    size = (max(1, round(width * scale)), height)
    out = []
    for p, bx, ax in zip(allp, boxes, anchors):
        c = Image.new('RGBA', (width, canvas_h), (0, 0, 0, 0))
        piece = p.crop((bx[0], top, bx[2], bottom))
        c.paste(piece, (half - (ax - bx[0]), 0), piece)
        out.append(c.resize(size, Image.LANCZOS))
    return out[:len(pieces)], out[len(pieces):]


if __name__ == '__main__':
    walk, wave = frames(76)
    print(len(walk), len(wave), walk[0].size)
    sp = os.environ.get('PREVIEW')
    if sp:
        big = [Image.alpha_composite(Image.new('RGBA', f.size, (255, 255, 255, 255)), f)
               .resize((f.width * 3, f.height * 3), Image.NEAREST) for f in walk + wave]
        strip = Image.new('RGBA', (sum(f.width for f in big), big[0].height), (255, 255, 255, 255))
        x = 0
        for f in big:
            strip.paste(f, (x, 0))
            x += f.width
        strip.save(sp)
