"""Good Job! recomp app icon (original art, no game assets): a taped cardboard box with a check badge on a teal rounded
square. Renders each size natively (supersampled), writes PNGs with alpha and a PNG-entry ICO. Standard library only.
Usage: python tools/app_icon.py docs/branding   (writes app-icon.ico and app-icon-256.png; icon-<size>.png too)"""
import math, os, struct, sys, zlib

TEAL = (23, 128, 138)
KRAFT = (217, 154, 78)
KRAFT_TOP = (237, 186, 112)
KRAFT_SIDE = (190, 128, 58)
TAPE = (168, 108, 44)
OUTLINE = (86, 52, 20)
WHITE = (255, 255, 255)

def rrect(x, y, x0, y0, x1, y1, r):
    cx, cy = min(max(x, x0 + r), x1 - r), min(max(y, y0 + r), y1 - r)
    return (x - cx) ** 2 + (y - cy) ** 2 <= r * r and x0 <= x <= x1 and y0 <= y <= y1

def poly(x, y, pts):  # convex, either winding
    s = 0
    for i in range(len(pts)):
        (ax, ay), (bx, by) = pts[i], pts[(i + 1) % len(pts)]
        c = (bx - ax) * (y - ay) - (by - ay) * (x - ax)
        if c != 0:
            if s == 0: s = 1 if c > 0 else -1
            elif (c > 0) != (s > 0): return False
    return True

def seg_d(x, y, a, b):
    (ax, ay), (bx, by) = a, b
    dx, dy = bx - ax, by - ay
    t = max(0, min(1, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(x - ax - t * dx, y - ay - t * dy)

def grow(pts, d):  # a convex polygon pushed out from its centre by d (for the outline)
    cx, cy = sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)
    out = []
    for px, py in pts:
        l = math.hypot(px - cx, py - cy)
        out.append((px + (px - cx) / l * d, py + (py - cy) / l * d))
    return out

FRONT = [(0.20, 0.46), (0.70, 0.46), (0.70, 0.84), (0.20, 0.84)]
TOP = [(0.20, 0.46), (0.70, 0.46), (0.82, 0.34), (0.32, 0.34)]
SIDE = [(0.70, 0.46), (0.82, 0.34), (0.82, 0.72), (0.70, 0.84)]
TAPE_TOP = [(0.42, 0.46), (0.50, 0.46), (0.62, 0.34), (0.54, 0.34)]
TAPE_FRONT = [(0.42, 0.46), (0.50, 0.46), (0.50, 0.60), (0.42, 0.60)]
BOX = [(0.20, 0.46), (0.32, 0.34), (0.82, 0.34), (0.82, 0.72), (0.70, 0.84), (0.20, 0.84)]
BADGE = (0.74, 0.26, 0.155)
CHECK = [(0.665, 0.262), (0.722, 0.318), (0.818, 0.205)]

def sample(x, y, o):
    """(r, g, b, a) at unit point (x, y); o: the outline width in unit coordinates."""
    if not rrect(x, y, 0.02, 0.02, 0.98, 0.98, 0.22):
        return None
    c = TEAL
    if poly(x, y, grow(BOX, o)): c = OUTLINE
    if poly(x, y, FRONT): c = KRAFT
    if poly(x, y, TOP): c = KRAFT_TOP
    if poly(x, y, SIDE): c = KRAFT_SIDE
    if poly(x, y, TAPE_TOP) or poly(x, y, TAPE_FRONT): c = TAPE
    bx, by, br = BADGE
    d = math.hypot(x - bx, y - by)
    if d <= br + o: c = OUTLINE if d > br else WHITE
    if d <= br and min(seg_d(x, y, CHECK[0], CHECK[1]), seg_d(x, y, CHECK[1], CHECK[2])) <= 0.03: c = TEAL
    return c

def render(size):
    ss = 4 if size <= 256 else 2
    o = max(0.012, 1.2 / size)  # (at least about a pixel of outline at small sizes)
    rows = []
    for py in range(size):
        row = bytearray()
        for px in range(size):
            r = g = b = n = 0
            for sy in range(ss):
                for sx in range(ss):
                    c = sample((px + (sx + 0.5) / ss) / size, (py + (sy + 0.5) / ss) / size, o)
                    if c: r += c[0]; g += c[1]; b += c[2]; n += 1
            a = n / (ss * ss)
            row += bytes((r // n, g // n, b // n, round(a * 255))) if n else b'\0\0\0\0'
        rows.append(bytes(row))
    return rows

def png(rows, size):
    raw = b''.join(b'\0' + r for r in rows)
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))

def ico(pngs):
    head = struct.pack('<HHH', 0, 1, len(pngs))
    off, entries = 6 + 16 * len(pngs), b''
    for s, d in pngs:
        entries += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(d), off)
        off += len(d)
    return head + entries + b''.join(d for _, d in pngs)

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
pngs = []
for s in (16, 32, 48, 256):
    d = png(render(s), s)
    pngs.append((s, d))
    open(os.path.join(out, f'icon-{s}.png'), 'wb').write(d)
open(os.path.join(out, 'app-icon.ico'), 'wb').write(ico(pngs))
open(os.path.join(out, 'app-icon-256.png'), 'wb').write(pngs[-1][1])
print('ok')
