"""The bench's screenshots compared: a PCSX2 run's and a port run's pictures of the same name (a route's `shot`), brought
to the same frame first (the black bars around the game's picture cut off: the port letterboxes a 16:9 picture in its
window, PCSX2 shows 4:3; both scaled to the game's own 640x448), then measured: each one's mean brightness, how far
they are apart (the mean difference, 0-255, and the share of the picture that differs clearly), with a picture of the
three side by side (PCSX2, the port, the difference made brighter).

Pillow is used when it is installed (faster); the standard library otherwise (png.py)."""
import os

import png

GAME_SIZE = (640, 448)
BAR = 10          # a row or column darker than this on average is a bar (or black)
CLEAR = 40        # a pixel differing by more than this (on its brightest channel) differs clearly

try:
    from PIL import Image
except ImportError:
    Image = None


def load(path):
    """(width, height, rows of RGB bytes)."""
    if Image is not None:
        with Image.open(path) as im:
            im = im.convert('RGB')
            w, h = im.size
            data = im.tobytes()
        return w, h, [bytearray(data[y * w * 3:(y + 1) * w * 3]) for y in range(h)]
    return png.read(path)


def luminance_rows(w, h, rows):
    return [sum(row[1::3]) / w for row in rows]  # green: close enough to brightness for finding bars


def crop_bars(w, h, rows):
    """The picture without its black bars (unchanged when it is all dark: a black screen)."""
    lines = luminance_rows(w, h, rows)
    top = next((y for y in range(h) if lines[y] > BAR), None)
    if top is None:
        return w, h, rows
    bottom = max(y for y in range(h) if lines[y] > BAR) + 1
    columns = [0.0] * w
    for row in rows[top:bottom]:
        greens = row[1::3]
        for x in range(w):
            columns[x] += greens[x]
    count = bottom - top
    left = next(x for x in range(w) if columns[x] / count > BAR)
    right = max(x for x in range(w) if columns[x] / count > BAR) + 1
    # Only bars worth the name (a few pixels of dark edge are the game's own picture).
    if top < h * 0.04 and h - bottom < h * 0.04:
        top, bottom = 0, h
    if left < w * 0.04 and w - right < w * 0.04:
        left, right = 0, w
    return right - left, bottom - top, [row[left * 3:right * 3] for row in rows[top:bottom]]


def scale(w, h, rows, size=GAME_SIZE):
    """Nearest-neighbour scaling to `size` (enough to compare: both sides are scaled the same way)."""
    tw, th = size
    xs = [min(w - 1, int((x + 0.5) * w / tw)) for x in range(tw)]
    out = []
    for y in range(th):
        source = rows[min(h - 1, int((y + 0.5) * h / th))]
        line = bytearray(tw * 3)
        for x, sx in enumerate(xs):
            line[x * 3:x * 3 + 3] = source[sx * 3:sx * 3 + 3]
        out.append(line)
    return tw, th, out


def prepare(path):
    return scale(*crop_bars(*load(path)))


def measure(a, b):
    """Mean brightness of each, mean difference (0-255), share of clearly different pixels (0-1), the difference rows."""
    (w, h, ra), (_, _, rb) = a, b
    total_a = total_b = total_diff = clear = 0
    diff_rows = []
    for row_a, row_b in zip(ra, rb):
        diff = bytearray(len(row_a))
        for i in range(0, len(row_a), 3):
            d = max(abs(row_a[i] - row_b[i]), abs(row_a[i + 1] - row_b[i + 1]), abs(row_a[i + 2] - row_b[i + 2]))
            total_diff += d
            if d > CLEAR:
                clear += 1
            v = min(255, d * 4)
            diff[i] = diff[i + 1] = diff[i + 2] = v
        total_a += sum(row_a[1::3])
        total_b += sum(row_b[1::3])
        diff_rows.append(diff)
    n = w * h
    return total_a / n, total_b / n, total_diff / n, clear / n, diff_rows


def save_three(base, a, b, diff_rows):
    """The three pictures apart, at the game's size: <base>_pcsx2.png, <base>_port.png, <base>_diff.png (the report
    shows them under their names)."""
    w, h = a[0], a[1]
    png.write(base + '_pcsx2.png', w, h, a[2])
    png.write(base + '_port.png', w, h, b[2])
    png.write(base + '_diff.png', w, h, diff_rows)


def side_by_side(path, a, b, diff_rows):
    """PCSX2 | port | difference, at half the game's size."""
    (w, h, ra), (_, _, rb) = a, b
    hw, hh = w // 2, h // 2
    rows = []
    for y in range(hh):
        line = bytearray()
        for source in (ra[y * 2], rb[y * 2], diff_rows[y * 2]):
            half = bytearray(hw * 3)
            half[0::3], half[1::3], half[2::3] = source[0::6], source[1::6], source[2::6]
            line += half
        rows.append(line)
    png.write(path, hw * 3, hh, rows)


def zoom(base, a, b, diff_rows, cell=32):
    """Where the two pictures differ most, cut out of both (and of the difference) and doubled when small:
    <base>_zoom_pcsx2.png, _zoom_port.png, _zoom_diff.png; the box (x, y, w, h) in the game's 640x448, or None when the
    pictures differ nowhere or nearly everywhere (the whole picture is then the zoom)."""
    w, h = a[0], a[1]
    cols, rows = (w + cell - 1) // cell, (h + cell - 1) // cell
    counts = [[0] * cols for _ in range(rows)]
    clear_level = min(255, CLEAR * 4)  # the difference picture holds each pixel's difference times four
    total = 0
    for y, line in enumerate(diff_rows):
        row = counts[y // cell]
        for x in range(0, w * 3, 3):
            if line[x] > clear_level:
                row[x // 3 // cell] += 1
                total += 1
    if total == 0 or total > w * h * 0.6:
        return None
    best = max((counts[r][c], r, c) for r in range(rows) for c in range(cols))
    # The cells around the densest one that differ too (a quarter of its count or more), as one block.
    keep, todo, threshold = set(), [(best[1], best[2])], max(1, best[0] // 4)
    while todo:
        r, c = todo.pop()
        if (r, c) in keep or not (0 <= r < rows and 0 <= c < cols) or counts[r][c] < threshold:
            continue
        keep.add((r, c))
        todo += [(r + 1, c), (r - 1, c), (r, c + 1), (r, c - 1)]
    x0 = max(0, min(c for _, c in keep) * cell - cell // 2)
    y0 = max(0, min(r for r, _ in keep) * cell - cell // 2)
    x1 = min(w, (max(c for _, c in keep) + 1) * cell + cell // 2)
    y1 = min(h, (max(r for r, _ in keep) + 1) * cell + cell // 2)
    factor = 2 if (x1 - x0) <= w // 2 and (y1 - y0) <= h // 2 else 1
    for suffix, source in (('pcsx2', a[2]), ('port', b[2]), ('diff', diff_rows)):
        out = []
        for y in range(y0, y1):
            part = source[y][x0 * 3:x1 * 3]
            if factor == 2:
                wide = bytearray(len(part) * 2)
                for i in range(3):
                    wide[i::6] = part[i::3]
                    wide[3 + i::6] = part[i::3]
                out += [wide, bytearray(wide)]
            else:
                out.append(bytearray(part))
        png.write(f'{base}_zoom_{suffix}.png', (x1 - x0) * factor, (y1 - y0) * factor, out)
    return x0, y0, x1 - x0, y1 - y0


def compare_folders(pcsx2_dir, port_dir, out_dir):
    """Each name in both folders compared; the table's lines."""
    os.makedirs(out_dir, exist_ok=True)
    names = sorted(set(os.listdir(pcsx2_dir)) & set(os.listdir(port_dir)))
    names = [n for n in names if n.endswith('.png')]
    lines = [f'{"shot":<20} {"PCSX2":>6} {"port":>6} {"mean diff":>9} {"differs":>8}   (brightness and difference: 0-255)']
    for name in names:
        a = prepare(os.path.join(pcsx2_dir, name))
        b = prepare(os.path.join(port_dir, name))
        bright_a, bright_b, diff, clear, diff_rows = measure(a, b)
        side_by_side(os.path.join(out_dir, name), a, b, diff_rows)
        save_three(os.path.join(out_dir, name[:-4]), a, b, diff_rows)
        box = zoom(os.path.join(out_dir, name[:-4]), a, b, diff_rows)
        if box:
            with open(os.path.join(out_dir, name[:-4] + '_zoom.txt'), 'w', encoding='utf-8') as f:
                f.write('%d %d %d %d\n' % box)
        lines.append(f'{name[:-4]:<20} {bright_a:6.1f} {bright_b:6.1f} {diff:9.1f} {clear * 100:7.1f}%')
    def final(folder):  # the screenshots kept (not a still series, a dropped try or a folder)
        return {f for f in os.listdir(folder) if f.endswith('.png') and '~' not in f and '__' not in f}
    only = sorted(final(pcsx2_dir) ^ final(port_dir))
    if only:
        lines.append('in one run only: ' + ', '.join(only))
    return lines


DARK = 12  # a picture darker than this on average is a black screen (a fade, a load), never "at rest"


def nearly_same(a, b, clear_share=0.02, mean=3.0):
    """Two prepared pictures nearly the same: little of them differs clearly and the mean difference is small (a
    picture at rest, give or take a sparkle). Two black screens in a row are not (2026-12-11: a fade's first, black
    frames were taken for the screen at rest)."""
    bright_a, bright_b, diff, clear, _ = measure(a, b)
    return bright_a > DARK and bright_b > DARK and clear < clear_share and diff < mean
