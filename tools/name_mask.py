"""A partner's name as the screen keeps it: a 130x40 coverage mask, 4 bits a
pixel (high nibble first), drawn by tools/render_name.swift (macOS)."""
import os
import subprocess
import tempfile

from PIL import Image

W, H = 130, 40
BYTES = W * H // 2


def mask(name):
    here = os.path.dirname(os.path.abspath(__file__))
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, 'name.png')
        subprocess.run(['swift', os.path.join(here, 'render_name.swift'), name, out], check=True)
        px = list(Image.open(out).convert('L').getdata())
    assert len(px) == W * H
    q = [(p + 8) // 17 for p in px]
    return bytes((q[i] << 4) | q[i + 1] for i in range(0, len(q), 2))
