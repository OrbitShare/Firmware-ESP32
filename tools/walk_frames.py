"""Cut the walk-cycle sheet (assets/bunny_walk.png, 6 frames on flat blue)
into RGBA frames with the same canvas and the feet on one baseline."""
import os
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def walk_frames(height):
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
    # Columns with any opaque pixel -> runs = frames.
    alpha = rgba.getchannel('A')
    cols = [any(alpha.getpixel((x, y)) > 128 for y in range(0, h, 2)) for x in range(w)]
    runs, start = [], None
    for x, c in enumerate(cols + [False]):
        if c and start is None:
            start = x
        elif not c and start is not None:
            if x - start > 40:
                runs.append((start, x))
            start = None
    frames = [rgba.crop((a, 0, b, h)) for a, b in runs]
    boxes = [f.getbbox() for f in frames]
    top = min(b[1] for b in boxes)
    bottom = max(b[3] for b in boxes)
    width = max(b[2] - b[0] for b in boxes)
    canvas_h = bottom - top
    out_frames = []
    for f, b in zip(frames, boxes):
        c = Image.new('RGBA', (width, canvas_h), (0, 0, 0, 0))
        piece = f.crop((b[0], top, b[2], bottom))
        # Centre by the body, keep the baseline.
        c.paste(piece, ((width - piece.width) // 2, 0), piece)
        scale = height / canvas_h
        out_frames.append(c.resize((max(1, round(width * scale)), height), Image.LANCZOS))
    return out_frames


if __name__ == '__main__':
    fr = walk_frames(100)
    print(len(fr), fr[0].size)
    sp = os.environ.get('PREVIEW')
    if sp:
        big = [Image.alpha_composite(Image.new('RGBA', f.size, (255, 255, 255, 255)), f).resize((f.width * 3, f.height * 3), Image.NEAREST) for f in fr]
        big[0].save(sp, save_all=True, append_images=big[1:], duration=120, loop=0)
        strip = Image.new('RGBA', (sum(f.width for f in big), big[0].height), (255, 255, 255, 255))
        x = 0
        for f in big:
            strip.paste(f, (x, 0)); x += f.width
        strip.save(sp.replace('.gif', '.png'))
