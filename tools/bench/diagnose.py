"""The bench's diagnosis of a route: what the two runs say about a difference, put together to point at its cause.

  - the game's memory at each screenshot, PCSX2's against the port's (the game's own part: its executable's data and
    variables, ps2_disc.py): each side read twice in a row, a byte that changed between its two readings is moving
    data (a timer, an animation) and left out; what remains and still differs is the game's state that is not the same
    (a setting, a flag, a colour, a menu's position), by address, with its section of the executable;
  - the port's log: its warnings and errors (missing files, unanswered calls...), and its lines on each screenshot's
    screen;
  - the first difference: where the port left PCSX2's way (port.py --follow's DIVERGED), else the first screenshot that
    differs;
  - all of it in bug_report.md, to paste into an issue as it is.

Used by bench.py (its report); standard library only."""
import json
import os
import re
import struct
import zlib

CHUNK = 256
GAP = 8            # differing bytes this close together are one run
SHOWN = 30         # runs shown a screenshot
LOG_WORDS = re.compile(r'error|warn|fail|missing|not found|unknown|unanswered|fault|assert|NOT WRITTEN|cannot|could not',
                       re.I)


def _load(path):
    try:
        with open(path, 'rb') as f:
            return zlib.decompress(f.read())
    except (OSError, zlib.error):
        return None


def section_of(memory, address):
    for name, start, size in memory.get('sections', []):
        if start <= address < start + size:
            return name
    return '?'


POINTERS = (0x00080000, 0x02000000)  # a word in this range, a multiple of 4: an address in the console's memory


def pointer_like(value):
    return POINTERS[0] <= value < POINTERS[1] and value % 4 == 0


def memory_diff(memory, pcsx2_dir, port_dir, label, names=None):
    """{'runs': [(address, length, pcsx2 bytes, port bytes)], 'differ': bytes, 'moving': bytes, 'pointers': words,
    'size'} or a note. A word whose two values are addresses (or one an address, the other 0) is left out and counted:
    where a thing was put in memory differs between PCSX2 and the port (the port's libraries are its own), not what
    the game holds."""
    pa, pb = _load(os.path.join(pcsx2_dir, f'{label}_a.bin.z')), _load(os.path.join(pcsx2_dir, f'{label}_b.bin.z'))
    qa, qb = _load(os.path.join(port_dir, f'{label}_a.bin.z')), _load(os.path.join(port_dir, f'{label}_b.bin.z'))
    missing = [who for who, data in (('PCSX2', pa), ('PCSX2', pb), ('port', qa), ('port', qb)) if data is None]
    if missing:
        return f'no memory reading from {" and ".join(sorted(set(missing)))}'
    size = min(len(pa), len(pb), len(qa), len(qb))
    start = memory['start']
    differ, moving, runs, current = 0, 0, [], None
    for offset in range(0, size, CHUNK):
        end = min(size, offset + CHUNK)
        if pa[offset:end] == qa[offset:end] and pa[offset:end] == pb[offset:end] and qa[offset:end] == qb[offset:end]:
            continue
        for i in range(offset, end):
            if pa[i] != pb[i] or qa[i] != qb[i]:
                moving += 1
                continue
            if pa[i] == qa[i]:
                continue
            differ += 1
            if current and i - current[1] <= GAP:
                current[1] = i + 1
            else:
                current = [i, i + 1]
                runs.append(current)
    # Addresses left out, word by word (a run cut where they were).
    pointers, kept, differ = 0, [], 0
    for first, last in runs:
        piece = None
        word = first & ~3
        while word < last:
            if word + 4 <= size:
                va, vb = int.from_bytes(pa[word:word + 4], 'little'), int.from_bytes(qa[word:word + 4], 'little')
                is_pointer = (pointer_like(va) and (pointer_like(vb) or vb == 0)) or (pointer_like(vb) and va == 0)
            else:
                is_pointer = False
            lo, hi = max(word, first), min(word + 4, last)
            if is_pointer:
                pointers += 1
                if piece:
                    kept.append(piece)
                    piece = None
            else:
                for i in range(lo, hi):
                    if pa[i] != qa[i]:
                        differ += 1
                        if piece and i - piece[1] <= GAP:
                            piece[1] = i + 1
                        elif piece:
                            kept.append(piece)
                            piece = [i, i + 1]
                        else:
                            piece = [i, i + 1]
            word += 4
        if piece:
            kept.append(piece)
    out = [(start + first, last - first, pa[first:last], qa[first:last]) for first, last in kept]
    return {'runs': out, 'differ': differ, 'moving': moving, 'pointers': pointers, 'size': size}


def describe_run(memory, run, names):
    address, length, a, b = run
    shown = 16
    text = (f'0x{address:08x}  {length:5d} B  {section_of(memory, address):<10} PCSX2 {a[:shown].hex(" ")}'
            f'{" ..." if length > shown else ""}  |  port {b[:shown].hex(" ")}{" ..." if length > shown else ""}')
    if length <= 4:
        text += f'  (as a number: {int.from_bytes(a, "little")} / {int.from_bytes(b, "little")}'
        if length == 4 and address % 4 == 0:
            float_a, float_b = struct.unpack('<f', a)[0], struct.unpack('<f', b)[0]
            if all(1e-6 < abs(v) < 1e7 for v in (float_a, float_b)):
                text += f'; as a float: {float_a:g} / {float_b:g}'
        text += ')'
    name = names.get(address) if names else None
    return text + (f'  [{name}]' if name else '')


def memory_lines(memory, diff, names):
    if isinstance(diff, str):
        return [diff]
    if not diff['runs']:
        return [f'the same: {diff["size"]} bytes compared, {diff["moving"]} moving and {diff.get("pointers", 0)} addresses left out']
    sections = {}
    for run in diff['runs']:
        sections[section_of(memory, run[0])] = sections.get(section_of(memory, run[0]), 0) + run[1]
    lines = [f'{diff["differ"]} bytes differ in {len(diff["runs"])} place(s) ({diff["size"]} compared, {diff["moving"]} '
             f'moving and {diff.get("pointers", 0)} addresses left out); by section: ' + ', '.join(f'{k} {v} B' for k, v in sorted(sections.items(), key=lambda x: -x[1]))]
    # The small ones first (a variable is a few bytes; a buffer, many), then by address.
    ordered = sorted(diff['runs'], key=lambda r: (r[1] > 16, r[0]))
    lines += [describe_run(memory, run, names) for run in ordered[:SHOWN]]
    if len(ordered) > SHOWN:
        lines.append(f'... and {len(ordered) - SHOWN} more')
    return lines


def log_lines(log_path, scenes, shots, scene_log):
    """(the log's warnings [text, count], {shot: its screen's lines})."""
    if not log_path or not os.path.isfile(log_path):
        return [], {}
    lines = open(log_path, encoding='utf-8', errors='replace').read().splitlines()
    warnings = {}
    for line in lines:
        if LOG_WORDS.search(line):
            key = re.sub(r'\d+', '#', line.strip())[:200]
            if key not in warnings:
                warnings[key] = [line.strip()[:300], 0]
            warnings[key][1] += 1
    by_shot = {}
    pattern = re.compile(scene_log)
    marks = [(i, int(m.group(3)) if m.re.groups >= 3 and m.group(3) else int(m.group(1)))
             for i, line in enumerate(lines) for m in [pattern.search(line)] if m]
    for shot, frame in shots.items():
        if frame is None:
            continue
        begin = max((i for i, f in marks if f <= frame), default=None)
        if begin is None:
            continue
        end = next((i for i, f in marks if i > begin), len(lines))
        part = [l.strip()[:300] for l in lines[begin + 1:end] if l.strip() and not pattern.search(l)]
        by_shot[shot] = part[:25] + ([f'... ({len(part) - 25} more lines)'] if len(part) > 25 else [])
    return sorted(warnings.values(), key=lambda w: -w[1])[:40], by_shot


def diagnose(pcsx2_timeline, port_timeline, shot_lines, scene_log, names=None, aligned=None):
    """The route's diagnosis: {'first', 'shots': {name: {'pcsx2_frame', 'port_frame', 'screen', 'delta', 'memory':
    [lines]}}, 'warnings', 'log': {name: lines}, 'divergence'}."""
    out = {'first': '', 'shots': {}, 'warnings': [], 'log': {}, 'divergence': ''}
    if not pcsx2_timeline or not port_timeline:
        out['first'] = 'no timeline from one of the runs: no diagnosis'
        return out
    memory = port_timeline.get('memory') or pcsx2_timeline.get('memory')
    pcsx2_ram, port_ram = pcsx2_timeline.get('ram'), port_timeline.get('ram')
    placed = {p['what']: p for p in port_timeline.get('placed', []) if p['kind'] == 'shot'}
    for name, p in placed.items():
        info = {'pcsx2_frame': p['pcsx2_frame'], 'port_frame': p['port_frame'], 'screen': p.get('anchor_scene'),
                'delta': p.get('delta'), 'memory': []}
        if aligned and name in aligned:
            info['lag'], info['chosen'] = aligned[name]['lag'], aligned[name]['chosen']
            info['edge'] = aligned[name].get('edge', False)
        if memory and pcsx2_ram and port_ram and p['port_frame'] is not None:
            info['memory'] = memory_lines(memory, memory_diff(memory, pcsx2_ram, port_ram, name, names), names)
        out['shots'][name] = info
    log = os.path.join(port_timeline['run'], 'port.log') if port_timeline.get('run') else None
    out['warnings'], out['log'] = log_lines(log, port_timeline.get('scenes', []),
                                            {n: p['port_frame'] for n, p in placed.items()}, scene_log)
    out['divergence'] = port_timeline.get('divergence', '')
    differing = []
    for line in shot_lines[1:]:
        m = re.match(r'(\S+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)%', line)
        if m and float(m.group(5)) > 2:
            differing.append((m.group(1), float(m.group(5))))
    order = [p['what'] for p in port_timeline.get('placed', []) if p['kind'] == 'shot']
    differing.sort(key=lambda d: order.index(d[0]) if d[0] in order else len(order))
    gains = []
    for line in shot_lines[1:]:
        m = re.search(r'x([\d.]+) x([\d.]+) x([\d.]+)\s+([\d.]+)%', line)
        if m:
            gains.append(sum(float(m.group(k)) for k in (1, 2, 3)) / 3)
    out['brightness'] = ''
    if len(gains) >= 2 and (all(g > 1.1 for g in gains) or all(g < 0.9 for g in gains)):
        out['brightness'] = (f'the port\'s picture is {"brighter" if gains[0] > 1 else "darker"} than PCSX2\'s on every '
                             f'screenshot (x{min(gains):.2f} to x{max(gains):.2f}): a difference of the whole picture '
                             '(colours, blending, a brightness setting), see "differs then" for what remains once matched')
    moves = [(int(m.group(1)), int(m.group(2))) for line in shot_lines[1:]
             for m in [re.search(r'moved ([+-]\d+),([+-]\d+)', line)] if m]
    out['offset'] = ''
    if len(moves) >= 2 and len(set(moves)) <= 2 and all(m != (0, 0) for m in moves):
        dx = sorted(m[0] for m in moves)[len(moves) // 2]
        dy = sorted(m[1] for m in moves)[len(moves) // 2]
        where = ([f'{abs(dy)} pixel(s) {"higher" if dy < 0 else "lower"}'] if dy else []) + \
                ([f'{abs(dx)} pixel(s) {"to the left" if dx < 0 else "to the right"}'] if dx else [])
        out['offset'] = (f'the port\'s picture sits {" and ".join(where)} than PCSX2\'s on the screenshots (in the game\'s '
                         'pixels; brought back before comparing)')
    if out['divergence']:
        out['first'] = 'the port left PCSX2\'s way: ' + out['divergence']
    elif differing:
        name, share = differing[0]
        info = out['shots'].get(name, {})
        where = (f' (PCSX2 frame {info.get("pcsx2_frame")}, port frame {info.get("port_frame")}, '
                 f'{info.get("delta")} frames into screen 0x{info["screen"]:x})') if info.get('screen') is not None else ''
        memory_note = info.get('memory', [''])[0] if info.get('memory') else ''
        out['first'] = f'screenshot {name}{where}: {share:.1f} % of the picture differs clearly' + (
            f'; memory: {memory_note}' if memory_note else '')
    else:
        out['first'] = 'none: every screenshot is the same (within 2 %)'
    if out['brightness']:
        out['first'] = out['brightness'] + '. ' + out['first']
    if out['offset']:
        out['first'] = out['offset'] + '. ' + out['first']
    return out


def bug_report(game_name, route, run_text, problems, diagnosis, shot_lines, folder):
    """The route's report as Markdown (bug_report.md beside the pictures): to paste into an issue."""
    built = run_text.split('\n\n', 1)[1].strip() if '\n\n' in run_text else ''
    out = [f'# Bench: {game_name}, route {route}', '']
    if built:
        out += ['Build:', '```', built, '```', '']
    out += ['## First difference', '', diagnosis.get('first') or 'none', '']
    if problems:
        out += ['## Problems', ''] + [f'- ({s}) {t}' for s, t in problems] + ['']
    for line in shot_lines[1:]:
        name = line.split()[0] if line.strip() else ''
        info = diagnosis['shots'].get(name)
        if not info:
            continue
        out += [f'## Screenshot {name}', '', '```', shot_lines[0], line, '```', '']
        if info.get('screen') is not None:
            out.append(f'PCSX2 frame {info["pcsx2_frame"]}, port frame {info["port_frame"]}: '
                       f'{info["delta"]} frames into screen 0x{info["screen"]:x}.')
        if info.get('lag') is not None:
            out.append(f'The port\'s closest picture: its frame {info["chosen"]}, {info["lag"]:+d} from the moment' +
                       (' (at the edge of the frames captured: the same picture may be further, not compared)' if info.get('edge') else '.'))
        pictures = [f'shots/{name}_{k}.png' for k in ('pcsx2', 'port', 'diff')]
        if os.path.isfile(os.path.join(folder, 'shots', f'{name}_zoom_pcsx2.png')):
            pictures += [f'shots/{name}_zoom_{k}.png' for k in ('pcsx2', 'port', 'diff')]
        out += ['Pictures (in the report\'s folder): ' + ', '.join(pictures), '']
        if info.get('memory'):
            out += ['Memory (PCSX2 against the port, moving data left out):', '```'] + info['memory'] + ['```', '']
        if diagnosis['log'].get(name):
            out += ["The port's log on that screen:", '```'] + diagnosis['log'][name] + ['```', '']
    if diagnosis.get('warnings'):
        out += ["## The port's log: warnings and errors", '', '```']
        out += [f'{count:5d}x  {text}' for text, count in diagnosis['warnings']] + ['```', '']
    return '\n'.join(out)
