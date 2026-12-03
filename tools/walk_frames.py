"""Cut the walk-cycle sheet (assets/bunny_walk.png, 6 frames on flat blue)
into RGBA frames on one canvas: feet on one baseline and the body (not the
swinging flag) in the same place, so the walk does not jitter and a mirrored
frame turns on the spot. assets/bunny_front.png (4 frames, same flat blue)
is the bunny facing the viewer, waving its flag."""
import os
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Body centre = left edge of the frame (the backpack) + this many sheet px.
BODY_FROM_LEFT = 70


def _keyed(name='bunny_walk.png'):
    src = Image.open(os.path.join(ROOT, 'assets', name)).convert('RGB')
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


def _legs_centre(piece):
    """x of the middle of the feet (bottom fifth), in the piece's pixels."""
    bx = piece.getbbox()
    alpha = piece.getchannel('A')
    xs = [x for y in range(bx[3] - (bx[3] - bx[1]) // 5, bx[3], 2)
          for x in range(bx[0], bx[2]) if alpha.getpixel((x, y)) > 128]
    return sum(xs) / len(xs)


def _place(pieces, anchors, height):
    """Scale a set to `height` (ears to feet); return (images, anchor x)."""
    boxes = [p.getbbox() for p in pieces]
    top = min(b[1] for b in boxes)
    bottom = max(b[3] for b in boxes)
    scale = height / (bottom - top)
    out = []
    for p, b, ax in zip(pieces, boxes, anchors):
        crop = p.crop((b[0], top, b[2], bottom))
        img = crop.resize((max(1, round(crop.width * scale)), height), Image.LANCZOS)
        out.append((img, (ax - b[0]) * scale))
    return out


def frames(height):
    """(walk frames, front-facing wave frames): one canvas size, body centre
    in the middle, scaled so ears-to-feet is `height`."""
    walk = _keyed('bunny_walk.png')
    walk_pieces = [walk.crop((a, 0, b, walk.height)) for a, b in _runs(walk)]
    walk_anchor = [p.getbbox()[0] + BODY_FROM_LEFT for p in walk_pieces]
    front = _keyed('bunny_front.png')
    front_pieces = [front.crop((a, 0, b, front.height)) for a, b in _runs(front)]
    # Front view: the body is centred on the feet.
    front_anchor = [_legs_centre(p) for p in front_pieces]

    placed = _place(walk_pieces, walk_anchor, height) + _place(front_pieces, front_anchor, height)
    half = max(max(ax, img.width - ax) for img, ax in placed)
    width = int(2 * half + 1)
    out = []
    for img, ax in placed:
        c = Image.new('RGBA', (width, height), (0, 0, 0, 0))
        c.paste(img, (round(width / 2 - ax), 0), img)
        out.append(c)
    n = len(walk_pieces)
    return out[:n], out[n:]


if __name__ == '__main__':
    walk, wave = frames(85)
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
