"""(02/01/2027, M3) A test's result in a form a program reads (an AI through the bench's MCP server, mcp_bench.py):
the report's lines grouped by their heading, the first difference, whether the pass is valid, the pictures.

Written by replay.py at the end of a test (queue/<test>.json beside the queue's <test>.out, and result.json in the
test's own folder); read by mcp_bench.py. Nothing in it is new: every value is taken from the report's own lines,
which stay the reference (the text report is unchanged)."""
import json
import os
import re
import time

VERSION = 1
HEADING = re.compile(r'^([A-Z][A-Z0-9]*(?: [A-Z0-9][A-Z0-9]*)*)(?=[ :(])')
FIRST = re.compile(r'FIRST DIFFERENCE at PCSX2 vsync (\d+) / port frame (\d+)')
PICTURE = ('.png', '.jpg')


def summarize(lines, test=None, recording=None, argv=None, started=None):
    """the report's lines (the text printed at the end of a test) as a dict"""
    lines = [l for l in lines if l is not None]
    sections = {}
    current = None
    for l in lines:
        if not l.strip():
            continue
        m = HEADING.match(l)
        if m and not l.startswith(' '):
            current = m.group(1)
            sections.setdefault(current, []).append(l)
        elif l.startswith(' ') and current:
            sections[current].append(l)
        else:
            current = None
            sections.setdefault('OTHER', []).append(l)
    first = None
    for l in lines:
        m = FIRST.search(l)
        if m:
            first = {'pcsx2_vsync': int(m.group(1)), 'port_frame': int(m.group(2)), 'text': l.strip()}
            break
    invalid = [l.strip() for l in lines if 'NOT VALID' in l]
    sheets = None
    for l in lines:
        m = re.match(r'sheets: \d+ .* in (\S+?);', l)
        if m:
            sheets = m.group(1)
    pictures = []
    if sheets and os.path.isdir(sheets):
        pictures = sorted(os.path.join(sheets, f) for f in os.listdir(sheets) if f.lower().endswith(PICTURE))
    causes = [l.strip() for l in lines if l.startswith(('CAUSE', 'ACTIVITY ORIGIN', 'ORIGIN'))]
    return {
        'version': VERSION,
        'test': test,
        'recording': recording,
        'command': argv,
        'started': started,
        'finished': time.strftime('%Y-%m-%d %H:%M:%S %Z'),
        'valid': not invalid,
        'not_valid': invalid,
        'first_difference': first,
        'causes': causes,
        'sheets': sheets,
        'pictures': pictures,
        'sections': sections,
        'lines': lines,
    }


def write(data, *paths):
    """the dict written to each path (a temporary file renamed: a reader never sees half of it)"""
    for path in paths:
        if not path:
            continue
        try:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            tmp = path + '.tmp'
            with open(tmp, 'w', encoding='utf-8') as fh:
                json.dump(data, fh, ensure_ascii=False, indent=1)
            os.replace(tmp, path)
        except OSError as e:
            print(f'RESULT JSON: not written to {path} ({e})', flush=True)
