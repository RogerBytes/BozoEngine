#!/usr/bin/env python3
"""(02/01/2027, M3) The bench's MCP server: an AI (or any MCP client) reads the bench's results and drives its queue,
over the standard input and output (MCP's stdio transport, JSON-RPC 2.0 one message a line). Python's standard library
only.

  python3 mcp_bench.py          started by the MCP client (its configuration names this command), never by hand

The tools:
  bench_status               the queue's status (queue/status.txt): running, waiting, the last done
  bench_rules                the bench's rules (RULES.txt), read before a series of tests
  bench_tests                the latest tests: their state and, when done, the first difference and whether valid
  bench_result               a test's result (queue/<test>.json, written by replay.py); its full text report if none
  bench_output               the end of a test's output (queue/<test>.out), as it comes while it runs
  bench_queue                a test added to the queue (queue/<test>.cmd): only the bench's own tools (bench_queue.py)
  bench_stop                 a test running stopped (queue/stop), or every one
  bench_picture              a picture of a test (its sheets: PCSX2 left, the port right), shown to the AI

Nothing here runs a test itself: the queue (bench_queue.py) does, as for a request dropped by hand. (02/01/2027) The
queue is started by this server when it is not running (no need to start it by hand or from its icon): at the server's
start and before each test queued, in the background, its output in queue/runner.log."""
import base64
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import bench_queue  # noqa: E402

QUEUE = os.path.join(HERE, 'queue')
RUNS = os.path.join(HERE, 'runs')
NAME = re.compile(r'^[A-Za-z0-9][A-Za-z0-9._-]{0,120}$')
PROTOCOL = '2025-06-18'
PROTOCOLS = ('2024-11-05', '2025-03-26', '2025-06-18')  # the versions whose tools messages are these
TOOLS = [
    {'name': 'bench_status', 'description': "The queue's status: the test running, those waiting, the last done.",
     'inputSchema': {'type': 'object', 'properties': {}}},
    {'name': 'bench_rules', 'description': "The bench's rules and method (RULES.txt), to read before a series of tests.",
     'inputSchema': {'type': 'object', 'properties': {}}},
    {'name': 'bench_tests', 'description': 'The latest tests, newest first: waiting, running or done (its exit code, '
                                           'whether the pass is valid, its first difference).',
     'inputSchema': {'type': 'object', 'properties': {'limit': {'type': 'integer', 'minimum': 1, 'maximum': 200}}}},
    {'name': 'bench_result', 'description': "A test's result: valid or not, the first difference, the causes found, "
                                            "the report's lines by heading, the pictures. The full text report when "
                                            "the test wrote no result file (an older test, or not a follow).",
     'inputSchema': {'type': 'object', 'required': ['test'],
                     'properties': {'test': {'type': 'string'},
                                    'with_lines': {'type': 'boolean', 'description': "the report's lines too"}}}},
    {'name': 'bench_output', 'description': "The end of a test's output, as it comes while it runs.",
     'inputSchema': {'type': 'object', 'required': ['test'],
                     'properties': {'test': {'type': 'string'},
                                    'lines': {'type': 'integer', 'minimum': 1, 'maximum': 2000}}}},
    {'name': 'bench_queue', 'description': 'Add a test to the queue: its name (the next free B number and a few words, '
                                           'e.g. 0-0-B083-p20-what) and one command line of a bench tool '
                                           '(replay.py, port.py, build.py...), as a request dropped in queue/.',
     'inputSchema': {'type': 'object', 'required': ['test', 'command'],
                     'properties': {'test': {'type': 'string'}, 'command': {'type': 'string'}}}},
    {'name': 'bench_stop', 'description': 'Stop a test running (its name), or every test running (no name).',
     'inputSchema': {'type': 'object', 'properties': {'test': {'type': 'string'}}}},
    {'name': 'bench_picture', 'description': "A picture of a test (a path from bench_result's pictures), shown.",
     'inputSchema': {'type': 'object', 'required': ['path'], 'properties': {'path': {'type': 'string'}}}},
]


def queue_running():
    """whether a queue (bench_queue.py) holds the queue's lock"""
    import fcntl
    try:
        fh = open(os.path.join(QUEUE, '.lock'), 'a')
    except OSError:
        return False
    try:
        fcntl.flock(fh, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        fh.close()
        return True
    fcntl.flock(fh, fcntl.LOCK_UN)
    fh.close()
    return False


def ensure_queue():
    """the queue started in the background when none runs; True when one runs (or was just started)"""
    if queue_running():
        return True
    import subprocess
    try:
        log = open(os.path.join(QUEUE, 'runner.log'), 'a', encoding='utf-8')
        subprocess.Popen([sys.executable, os.path.join(HERE, 'bench_queue.py')], cwd=HERE, stdout=log,
                         stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
        return True
    except OSError:
        return False


def text(s):
    return {'content': [{'type': 'text', 'text': s}]}


def read(path, tail=None):
    with open(path, encoding='utf-8', errors='replace') as fh:
        data = fh.read()
    if tail:
        data = '\n'.join(data.split('\n')[-tail:])
    return data


def test_name(args):
    name = str(args.get('test') or '')
    if not NAME.match(name):
        raise ValueError(f'not a test name: {name!r}')
    return name


def tests(limit=20):
    seen = {}
    for f in os.listdir(QUEUE):
        base, ext = os.path.splitext(f)
        if ext in ('.cmd', '.running', '.done', '.json'):
            seen.setdefault(base, set()).add(ext)
    rows = []
    for base, exts in seen.items():
        path = os.path.join(QUEUE, base)
        when = max(os.path.getmtime(path + e) for e in exts)
        row = {'test': base}
        if '.running' in exts:
            row['state'] = 'running'
        elif '.done' in exts:
            row['state'] = 'done'
            row['exit'] = read(path + '.done').split('\n')[0].strip()
        else:
            row['state'] = 'waiting'
        if '.json' in exts:
            try:
                data = json.load(open(path + '.json', encoding='utf-8'))
                row['valid'] = data.get('valid')
                row['first_difference'] = (data.get('first_difference') or {}).get('text')
            except (OSError, ValueError):
                pass
        rows.append((when, row))
    return [r for _, r in sorted(rows, key=lambda x: -x[0])[:limit]]


def call(name, args):
    if name == 'bench_status':
        return text(read(os.path.join(QUEUE, 'status.txt')))
    if name == 'bench_rules':
        return text(read(os.path.join(HERE, 'RULES.txt')))
    if name == 'bench_tests':
        return text(json.dumps(tests(int(args.get('limit') or 20)), ensure_ascii=False, indent=1))
    if name == 'bench_result':
        test = test_name(args)
        path = os.path.join(QUEUE, test + '.json')
        if os.path.isfile(path):
            data = json.load(open(path, encoding='utf-8'))
            if not args.get('with_lines'):
                data.pop('lines', None)
            return text(json.dumps(data, ensure_ascii=False, indent=1))
        out = os.path.join(QUEUE, test + '.out')
        if os.path.isfile(out):
            return text('(no result file: the text report)\n' + read(out, tail=400))
        raise ValueError(f'no test {test}')
    if name == 'bench_output':
        return text(read(os.path.join(QUEUE, test_name(args) + '.out'), tail=int(args.get('lines') or 200)))
    if name == 'bench_queue':
        test = test_name(args)
        command = str(args.get('command') or '').strip()
        if '\n' in command:
            raise ValueError('one command line only')
        argv, why = bench_queue.parse(command)
        if argv is None:
            raise ValueError(why)
        if any(os.path.exists(os.path.join(QUEUE, test + e)) for e in ('.cmd', '.running', '.done')):
            raise ValueError(f'{test}: already in the queue (a new name for a new test)')
        tmp = os.path.join(QUEUE, test + '.tmp')
        with open(tmp, 'w', encoding='utf-8') as fh:
            fh.write(command + '\n')
        os.replace(tmp, os.path.join(QUEUE, test + '.cmd'))
        started = '' if queue_running() else (' (the queue started)' if ensure_queue() else ' (the queue could not be '
                                                                                           'started: see queue/runner.log)')
        return text(f'{test}: queued{started}')
    if name == 'bench_stop':
        test = str(args.get('test') or '')
        if test and not NAME.match(test):
            raise ValueError(f'not a test name: {test!r}')
        with open(os.path.join(QUEUE, 'stop'), 'w', encoding='utf-8') as fh:
            fh.write(test)
        return text(f'stop asked: {test or "every test running"}')
    if name == 'bench_picture':
        path = os.path.realpath(str(args.get('path') or ''))
        if not path.startswith(os.path.realpath(RUNS) + os.sep) or not path.lower().endswith(('.png', '.jpg')):
            raise ValueError("only a test's picture (under the bench's runs/)")
        with open(path, 'rb') as fh:
            data = base64.b64encode(fh.read()).decode()
        return {'content': [{'type': 'image', 'data': data,
                             'mimeType': 'image/png' if path.lower().endswith('.png') else 'image/jpeg'},
                            {'type': 'text', 'text': path}]}
    raise KeyError(name)


def answer(msg):
    method, mid = msg.get('method'), msg.get('id')
    if method == 'initialize':
        # (02/01/2027) the version asked when it is one this server speaks, else its own (MCP's rule: the client then
        # decides whether it goes on)
        asked = (msg.get('params') or {}).get('protocolVersion')
        return {'protocolVersion': asked if asked in PROTOCOLS else PROTOCOL, 'capabilities': {'tools': {}},
                'serverInfo': {'name': 'bozo-bench', 'version': '1'}}
    if method == 'ping':
        return {}
    if method == 'tools/list':
        return {'tools': TOOLS}
    if method == 'tools/call':
        params = msg.get('params') or {}
        try:
            return call(params.get('name'), params.get('arguments') or {})
        except KeyError as e:
            raise LookupError(f'unknown tool {e}')
        except (OSError, ValueError) as e:
            return {'content': [{'type': 'text', 'text': str(e)}], 'isError': True}
    if mid is None:  # a notification (initialized, cancelled): no answer
        return None
    raise LookupError(f'unknown method {method}')


def main():
    os.makedirs(QUEUE, exist_ok=True)
    ensure_queue()
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            msg = json.loads(line)
        except ValueError:
            continue
        mid = msg.get('id')
        try:
            result = answer(msg)
            if mid is None:
                continue
            reply = {'jsonrpc': '2.0', 'id': mid, 'result': result}
        except LookupError as e:
            if mid is None:
                continue
            reply = {'jsonrpc': '2.0', 'id': mid, 'error': {'code': -32601, 'message': str(e)}}
        sys.stdout.write(json.dumps(reply, ensure_ascii=False) + '\n')
        sys.stdout.flush()


if __name__ == '__main__':
    main()
