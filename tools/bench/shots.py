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
    """The picture without its black bars (unchanged when it is all dark: a black screen). (12/12: the port's 640x480
    window has no bars, the game's picture fills it; cutting 16 rows there scaled the pictures apart.)"""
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
    # A dark picture's rows can pass while no column's green does (a red or blue picture): then no side bars.
    lit = [x for x in range(w) if columns[x] / count > BAR]
    left, right = (lit[0], lit[-1] + 1) if lit else (0, w)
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


SHIFT = 1  # pixels: how far a picture may sit from the other and still be the same


def measure(a, b):
    """Mean brightness of each, mean difference (0-255), share of clearly different pixels (0-1), the difference rows.
    A pixel's difference is the smallest one with the other picture moved by up to SHIFT pixels each way (both ways
    round): PCSX2 and the port place and filter the game's picture a pixel or so apart, which otherwise lit up every
    edge of the picture as a difference (2026-12-11: half of a menu "differing" that was the same). With Pillow; the
    plain pixel-by-pixel comparison without it."""
    if Image is not None:
        return _measure_shifted(a, b)
    return _measure_plain(a, b)


def _measure_shifted(a, b):
    from PIL import ImageChops, ImageStat
    w, h = a[0], a[1]
    image_a = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in a[2]))
    image_b = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in b[2]))

    def channel_max(image):
        r, g, b_ = image.split()
        return ImageChops.lighter(ImageChops.lighter(r, g), b_)

    def closest(x, y):
        best = None
        for dx in range(-SHIFT, SHIFT + 1):
            for dy in range(-SHIFT, SHIFT + 1):
                d = channel_max(ImageChops.difference(x, ImageChops.offset(y, dx, dy)))
                best = d if best is None else ImageChops.darker(best, d)
        return best

    d = ImageChops.lighter(closest(image_a, image_b), closest(image_b, image_a))
    histogram = d.histogram()
    n = w * h
    total_diff = sum(v * c for v, c in enumerate(histogram))
    clear = sum(histogram[CLEAR + 1:])
    bright_a = ImageStat.Stat(image_a.split()[1]).mean[0]
    bright_b = ImageStat.Stat(image_b.split()[1]).mean[0]
    shown = d.point(lambda v: min(255, v * 4)).convert('RGB').tobytes()
    diff_rows = [bytearray(shown[y * w * 3:(y + 1) * w * 3]) for y in range(h)]
    return bright_a, bright_b, total_diff / n, clear / n, diff_rows


def _measure_plain(a, b):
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


REACH = 8  # pixels: how far the port's picture is searched for PCSX2's, each way


def find_offset(a, b, reach=REACH):
    """(dx, dy): where the port's picture sits against PCSX2's, in the game's pixels (2026-12-12: the title 4 pixels
    higher in the port; with a tolerance of one pixel, the whole picture differed and looked like another moment).
    (0, 0) without Pillow."""
    if Image is None:
        return 0, 0
    from PIL import ImageChops, ImageStat
    w, h = a[0], a[1]
    image_a = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in a[2])).convert('L')
    image_b = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in b[2])).convert('L')
    inner = (reach, reach, w - reach, h - reach)  # leave out the edges the shift wraps
    part_a = image_a.crop(inner)
    best = None
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            moved = ImageChops.offset(image_b, -dx, -dy).crop(inner)
            d = ImageStat.Stat(ImageChops.difference(part_a, moved)).mean[0]
            if best is None or d < best[0] - 1e-9 or (abs(d - best[0]) < 1e-9 and abs(dx) + abs(dy) < abs(best[1]) + abs(best[2])):
                best = (d, dx, dy)
    return best[1], best[2]


def moved(b, offset):
    """The port's prepared picture moved by -offset (brought onto PCSX2's), the edges left as they were."""
    dx, dy = offset
    if (dx, dy) == (0, 0) or Image is None:
        return b
    from PIL import ImageChops
    w, h = b[0], b[1]
    image = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in b[2]))
    data = ImageChops.offset(image, -dx, -dy).tobytes()
    return w, h, [bytearray(data[y * w * 3:(y + 1) * w * 3]) for y in range(h)]


def colour_gain(a, b):
    """How much brighter the port's picture is than PCSX2's (the ratio of their means, red, green, blue), and the share
    that still differs clearly once the port's is brought to PCSX2's brightness (a picture brighter everywhere, or one
    that differs in places). None without Pillow."""
    if Image is None:
        return None
    from PIL import ImageStat
    w, h = a[0], a[1]
    image_a = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in a[2]))
    image_b = Image.frombytes('RGB', (w, h), b''.join(bytes(r) for r in b[2]))
    means_a, means_b = ImageStat.Stat(image_a).mean, ImageStat.Stat(image_b).mean
    gains = [mb / ma if ma > 1 else 1.0 for ma, mb in zip(means_a, means_b)]
    scaled = Image.merge('RGB', [c.point(lambda v, g=g: min(255, int(v / g + 0.5)) if g > 0 else v)
                                 for c, g in zip(image_b.split(), gains)])
    data = scaled.tobytes()
    _, _, _, clear, _ = measure(a, (w, h, [bytearray(data[y * w * 3:(y + 1) * w * 3]) for y in range(h)]))
    return gains, clear


# Which frame a picture is: the one comparison the bench uses to choose the port's frame for a PCSX2 screenshot, the
# same as capture_test.py's (12/12: validated by eye, frame by frame, on the title screen: 20 frames of 20). Grey,
# scaled, the whole picture (nothing cropped: nothing to crop differently), the port's picture moved once to sit on
# PCSX2's, then the closest picture, nothing else (no tie-break towards the moment asked: it chose 9 frames off).
FRAME_SIZE = (320, 240)
FRAME_OFFSET = 4  # pixels at FRAME_SIZE: how far the port's picture may sit from PCSX2's


def frame_picture(path):
    from PIL import Image as Pil
    with Pil.open(path) as im:
        return im.convert('L').resize(FRAME_SIZE, Pil.BILINEAR)


def frame_difference(a, b, offset=(0, 0)):
    """Mean difference (0-255) with b moved by offset, over the part both cover."""
    from PIL import ImageChops, ImageStat
    dx, dy = offset
    w, h = FRAME_SIZE
    box_a = (max(0, dx), max(0, dy), w + min(0, dx), h + min(0, dy))
    box_b = (max(0, -dx), max(0, -dy), w + min(0, -dx), h + min(0, -dy))
    return ImageStat.Stat(ImageChops.difference(a.crop(box_a), b.crop(box_b))).mean[0]


def frame_offset(reference, candidates):
    """Where the port's picture sits: on the candidate closest to the reference as they are, the offset closest."""
    near = min(candidates, key=lambda c: frame_difference(reference, c))
    return min(((dx, dy) for dx in range(-FRAME_OFFSET, FRAME_OFFSET + 1) for dy in range(-FRAME_OFFSET, FRAME_OFFSET + 1)),
               key=lambda o: frame_difference(reference, near, o))


def closest_frame(reference, pictures, offset):
    """{frame: picture}: (the closest frame, its difference)."""
    scores = {f: frame_difference(reference, p, offset) for f, p in pictures.items()}
    best = min(scores, key=scores.get)
    return best, scores[best]


def burst_choice(burst, pictures, offset):
    """The port's frame for a burst of PCSX2 pictures: burst [(frames after the first, picture)], pictures {port frame:
    picture}. Each frame of the port tried as the first one: the mean difference of the whole burst laid on the port's
    frames from it (every one of them captured); the closest. (frame, mean difference), or (None, None). The bench and
    capture_test.py choose with this (12/12: 20 consecutive frames found at one lag, checked by eye; one picture alone
    chose wrong where the screen moved little)."""
    best = None
    for first in sorted(pictures):
        if any(first + k not in pictures for k, _ in burst):
            continue
        mean = sum(frame_difference(picture, pictures[first + k], offset) for k, picture in burst) / len(burst)
        if best is None or mean < best[1]:
            best = (first, mean)
    return best if best else (None, None)


def align(pcsx2_dir, port_dir, choose=True):
    """Each PCSX2 screenshot given the port's capture closest to it among the frames captured around its moment
    (port.py's name__at<frame>.png), by the comparison above: copied as the port's <name>.png (with choose; without,
    the port's picture stays the one at its moment: the lag is the screen's, measured where it moves most). {name: {'asked',
    'chosen', 'lag', 'mean', 'edge'}} (lag: the chosen frame minus the moment asked), also in shots/aligned.json."""
    import json
    import shutil
    if not os.path.isdir(pcsx2_dir) or not os.path.isdir(port_dir):
        return {}  # no screenshot in one of the runs: nothing to line up
    frames_path = os.path.join(port_dir, 'frames.json')
    frames = json.load(open(frames_path, encoding='utf-8')) if os.path.isfile(frames_path) else {}
    out = {}
    for name in sorted(f[:-4] for f in os.listdir(pcsx2_dir) if f.endswith('.png') and '~' not in f and '__' not in f):
        candidates = [f[:-4] for f in os.listdir(port_dir) if f.startswith(name + '__at') and f.endswith('.png')]
        if not candidates or not os.path.isfile(os.path.join(port_dir, name + '.png')):
            continue
        asked = frames.get(name, 0)
        labels = {}
        for label in candidates + [name]:
            labels.setdefault(frames.get(label, 0), label)  # one picture a frame
        pictures = {f: frame_picture(os.path.join(port_dir, l + '.png')) for f, l in labels.items()}
        reference = frame_picture(os.path.join(pcsx2_dir, name + '.png'))
        # PCSX2's burst (probe.py: name__b<frames after the first>.png): the whole burst laid on the port's frames.
        burst = [(0, reference)] + sorted(
            (int(f[len(name) + 3:-4]), frame_picture(os.path.join(pcsx2_dir, f))) for f in os.listdir(pcsx2_dir)
            if f.startswith(name + '__b') and f.endswith('.png') and f[len(name) + 3:-4].isdigit())
        offset = frame_offset(reference, list(pictures.values()))
        chosen, mean = burst_choice(burst, pictures, offset)
        if chosen is None:
            continue
        edge = chosen in (min(pictures), max(pictures) - max(k for k, _ in burst))
        label = labels[chosen]
        # How much PCSX2's burst moves (the mean difference from frame to frame): the bursts that move most measure best.
        motion = (sum(frame_difference(burst[k][1], burst[k + 1][1]) for k in range(len(burst) - 1)) / (len(burst) - 1)
                  if len(burst) > 1 else 0.0)
        if choose and label != name:
            shutil.copy(os.path.join(port_dir, name + '.png'), os.path.join(port_dir, name + '__asked.png'))
            shutil.copy(os.path.join(port_dir, label + '.png'), os.path.join(port_dir, name + '.png'))
        out[name] = {'asked': asked, 'chosen': chosen, 'lag': chosen - asked, 'mean': round(mean, 2), 'edge': edge,
                     'offset': list(offset), 'burst': len(burst), 'motion': round(motion, 3)}
    with open(os.path.join(port_dir, 'aligned.json'), 'w', encoding='utf-8') as f:
        json.dump(out, f, indent=1)
    return out


def compare_folders(pcsx2_dir, port_dir, out_dir):
    """Each name in both folders compared; the table's lines."""
    os.makedirs(out_dir, exist_ok=True)
    names = sorted(set(os.listdir(pcsx2_dir)) & set(os.listdir(port_dir)))
    names = [n for n in names if n.endswith('.png') and '-cal' not in n and '__' not in n]  # the measuring bursts left out
    lines = [f'{"shot":<20} {"PCSX2":>6} {"port":>6} {"mean diff":>9} {"differs":>8}   {"port brighter (R G B)":<22} '
             f'{"differs then":>12}   {"port picture":<12}   (brightness and difference: 0-255; "then": once the port\'s '
             f'picture is brought to PCSX2\'s brightness; "moved": how far the port\'s picture sat from PCSX2\'s, in the '
             f'game\'s pixels, x then y, before both were compared)']
    for name in names:
        a = prepare(os.path.join(pcsx2_dir, name))
        b = prepare(os.path.join(port_dir, name))
        offset = find_offset(a, b)
        b = moved(b, offset)
        bright_a, bright_b, diff, clear, diff_rows = measure(a, b)
        side_by_side(os.path.join(out_dir, name), a, b, diff_rows)
        save_three(os.path.join(out_dir, name[:-4]), a, b, diff_rows)
        box = zoom(os.path.join(out_dir, name[:-4]), a, b, diff_rows)
        if box:
            with open(os.path.join(out_dir, name[:-4] + '_zoom.txt'), 'w', encoding='utf-8') as f:
                f.write('%d %d %d %d\n' % box)
        gain = colour_gain(a, b)
        extra = (f'   x{gain[0][0]:.2f} x{gain[0][1]:.2f} x{gain[0][2]:.2f}{"":<4} {gain[1] * 100:11.1f}%') if gain else ''
        lines.append(f'{name[:-4]:<20} {bright_a:6.1f} {bright_b:6.1f} {diff:9.1f} {clear * 100:7.1f}%{extra}'
                     f'   moved {offset[0]:+d},{offset[1]:+d}')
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
