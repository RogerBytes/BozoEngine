#!/usr/bin/env python3
"""The bench's command queue: runs the bench's own tools, one after another, from files dropped in a folder.

  python3 bench_queue.py      leave it running in a terminal; Ctrl+C stops it (and the command it is running)

Each request is a file queue/<name>.cmd holding one line: a bench tool and its arguments, e.g.
  port.py --pad-script games/sc3_pal/records/partie1/pad_script.txt --frames 1800 --shots 1792 --name test
Only the bench's tools are run (ALLOWED below), as `python3 <tool> <arguments>` in the bench's folder, never through
a shell: no other program, no pipes, no redirections. The built-in "kill-port" (nothing else on the line) stops a
port left running (sc3.exe) before the next run. A file queue/stop (any content) stops the request running; the
queue then goes on with the next one.

While it runs, the request is renamed <name>.running; its output (standard output and errors) goes to <name>.out as
it comes; at the end <name>.done holds "exit <code>" and the time it took. Requests run in their names' order.
"""
import os
import shlex
import signal
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
QUEUE = os.path.join(HERE, 'queue')
STALL_MINUTES = 25  # (24/12) a request silent that long is stopped (the lockstep's own wait is 15 minutes)
PARALLEL = 3  # (29/12) the port's own runs at a time (port.py; 01/01/2027: replay.py's tests too); everything else alone
ALLOWED = {'port.py', 'replay.py', 'build.py', 'discover.py', 'probe.py', 'capture_test.py', 'exact_test.py', 'retime.py'}
POLL = 1.0


def say(text):
    print(time.strftime('%H:%M:%S ') + text, flush=True)


def parse(line):
    """(argv, None) for a request allowed, (None, why) otherwise."""
    try:
        words = shlex.split(line)
    except ValueError as e:
        return None, f'unreadable: {e}'
    if not words:
        return None, 'empty'
    if words == ['kill-port']:
        return ['pkill', '-f', r'sc3\.exe'], None
    tool = words[0]
    if tool not in ALLOWED or os.path.basename(tool) != tool:
        return None, f'not a bench tool: {tool} (allowed: {", ".join(sorted(ALLOWED))})'
    if not os.path.isfile(os.path.join(HERE, tool)):
        return None, f'not found: {tool}'
    return [sys.executable, os.path.join(HERE, tool)] + words[1:], None


def run(name, slot=0):
    base = os.path.join(QUEUE, name)
    running = base + '.running'
    try:
        os.rename(base + '.cmd', running)
        write_status({'idle': None})
    except OSError:
        return
    RUNNING_NAMES.add(name)
    line = open(running, encoding='utf-8').read().strip().splitlines()
    line = line[0] if line else ''
    argv, why = parse(line)
    started = time.monotonic()
    with open(base + '.out', 'w', encoding='utf-8') as out:
        if argv is None:
            out.write(f'refused: {why}\n')
            code = 'refused'
            say(f'{name}: refused ({why})')
        else:
            say(f'{name}: {line}')
            # (01/01/2027, several tests at once) the test's name, its own folders by it (replay.py: follow/NAME/TEST)
            # and its slot (BENCH_SLOT: 0, 1, 2), each slot its own Wine prefix (runtime.py: run_prefix)
            env_ = dict(os.environ, BENCH_TEST=name, BENCH_SLOT=str(slot))
            process = subprocess.Popen(argv, cwd=HERE, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL,
                                       start_new_session=True, env=env_)
            try:
                # a file queue/stop stops the request running (15/12: a test to stop without Ctrl+C at the terminal)
                stop_file = os.path.join(QUEUE, 'stop')
                while True:
                    try:
                        code = process.wait(1)
                        break
                    except subprocess.TimeoutExpired:
                        # (24/12, 0-cause-auto-4ba6d0-1107: silent 57 minutes at PCSX2's 150/734 moments, the queue held)
                        # a request that writes nothing for STALL_MINUTES is stopped as stalled; the next one goes on
                        try:
                            silent = time.time() - os.path.getmtime(base + '.out')
                        except OSError:
                            silent = 0
                        if silent > STALL_MINUTES * 60:
                            os.killpg(process.pid, signal.SIGINT)
                            try:
                                process.wait(20)
                            except subprocess.TimeoutExpired:
                                os.killpg(process.pid, signal.SIGKILL)
                                process.wait()
                            # (25/12, A358: sc3.exe under Proton is outside the request's process group and kept
                            # running, the next run waited on the prefix) the port is stopped with it
                            subprocess.run(['pkill', '-f', r'sc3\.exe'], check=False)
                            code = f'stalled (nothing written for {STALL_MINUTES} min)'
                            say(f'{name}: {code}')
                            break
                        if os.path.exists(stop_file) and stop_is_for(stop_file, name):
                            os.killpg(process.pid, signal.SIGINT)
                            try:
                                process.wait(20)
                            except subprocess.TimeoutExpired:
                                os.killpg(process.pid, signal.SIGKILL)
                                process.wait()
                            # (25/12, A358: sc3.exe under Proton is outside the request's process group and kept
                            # running, the next run waited on the prefix) the port is stopped with it: every sc3.exe,
                            # so (01/01/2027) only once no other request runs (queue/stop empty: all of them stop)
                            STOPPED.add(name)
                            if len(RUNNING_NAMES - STOPPED) == 0:
                                subprocess.run(['pkill', '-f', r'sc3\.exe'], check=False)
                            code = 'stopped (queue/stop)'
                            say(f'{name}: stopped by queue/stop')
                            break
            except KeyboardInterrupt:
                os.killpg(process.pid, signal.SIGINT)
                try:
                    process.wait(20)
                except subprocess.TimeoutExpired:
                    os.killpg(process.pid, signal.SIGKILL)
                with open(base + '.done', 'w', encoding='utf-8') as done:
                    done.write(f'exit interrupted after {time.monotonic() - started:.0f} s\n')
                os.remove(running)
                raise
    RUNNING_NAMES.discard(name)
    STOPPED.discard(name)
    seconds = time.monotonic() - started
    with open(base + '.done', 'w', encoding='utf-8') as done:
        done.write(f'exit {code} after {seconds:.0f} s\n')
    os.remove(running)
    say(f'{name}: exit {code} after {seconds:.0f} s')
    # (21/12, 0-cause-trace-102fd0-1376: PCSX2's connection reset as it started, the chain's step lost) a run ended by
    # PCSX2 or the port gone (not by the bench's own error) made again once, first in the queue
    if code not in (0, 'refused') and not name.endswith('-again'):
        try:
            tail = open(base + '.out', encoding='utf-8', errors='replace').read()[-4000:]
        except OSError:
            tail = ''
        if any(k in tail for k in ('ConnectionResetError', 'BrokenPipeError', 'ConnectionRefusedError',
                                   'GS not opened')):
            again = os.path.join(QUEUE, ('0-' if not name.startswith('0-') else '') + name + '-again.cmd')
            with open(again, 'w', encoding='utf-8') as fh:
                fh.write(line + '\n')
            say(f'{name}: PCSX2 or the port gone, made again once ({os.path.basename(again)})')


STOPPED = set()  # (01/01/2027) the requests stopped by queue/stop
RUNNING_NAMES = set()  # the requests running now


def stop_is_for(path, name):
    """(01/01/2027, several tests at once) queue/stop holding a request's name stops that one (the file then removed);
    empty, it stops every request running (the file removed by the queue once none is left)."""
    try:
        target = open(path, encoding='utf-8').read().strip()
    except OSError:
        return False
    if not target:
        return True
    if target == name:
        try:
            os.remove(path)
        except OSError:
            pass
        return True
    return False


def write_status(state):
    """(21/12) queue/status.txt: what runs, what waits, the last ones done, and since when the queue is idle: read in one
    small file (a folder listing stops at 2000 names, the queue holds more: an idle queue looked busy or empty)."""
    try:
        names = os.listdir(QUEUE)
        waiting = sorted(f[:-4] for f in names if f.endswith('.cmd'))
        running = sorted(f[:-8] for f in names if f.endswith('.running'))
        done = sorted(((os.path.getmtime(os.path.join(QUEUE, f)), f[:-5]) for f in names if f.endswith('.done')),
                      reverse=True)[:15]
        now = time.time()
        lines = [f'updated {time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime(now))} UTC',
                 f'running: {" ".join(running) or "-"}',
                 f'waiting ({len(waiting)}): {" ".join(waiting) or "-"}',
                 'idle since: ' + (time.strftime('%H:%M:%S UTC', time.gmtime(state['idle'])) if state.get('idle') else '-'),
                 'last done:']
        for t, n in done:
            try:
                code = open(os.path.join(QUEUE, n + '.done'), encoding='utf-8').readline().strip()
            except OSError:
                code = '?'
            lines.append(f'  {time.strftime("%H:%M", time.gmtime(t))} {n}  ({code})')
        tmp = os.path.join(QUEUE, '.status.tmp')
        with open(tmp, 'w', encoding='utf-8') as fh:
            fh.write('\n'.join(lines) + '\n')
        os.replace(tmp, os.path.join(QUEUE, 'status.txt'))
    except OSError:
        pass


def main():
    os.makedirs(QUEUE, exist_ok=True)
    # One queue at a time (16/12: started at the session's opening as well as by its icon): a second one leaves at once
    import fcntl
    lock = open(os.path.join(QUEUE, '.lock'), 'w')
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        say('another bench queue is already running: this one stops')
        return
    for f in os.listdir(QUEUE):  # a request left running (a stop, the computer down): run again once, then told as interrupted
        if f.endswith('.running'):
            name = f[:-len('.running')]
            again = os.path.join(QUEUE, name + '.again')
            if not os.path.exists(again):
                open(again, 'w').close()
                os.replace(os.path.join(QUEUE, f), os.path.join(QUEUE, name + '.cmd'))
                say(f'{name}: left running (the queue or the computer stopped), run again')
                continue
            with open(os.path.join(QUEUE, name + '.done'), 'w', encoding='utf-8') as done:
                done.write('exit interrupted (the queue stopped)\n')
            os.remove(os.path.join(QUEUE, f))
    say(f'waiting for requests in {QUEUE} (Ctrl+C to stop)')
    own_mtime = os.path.getmtime(os.path.abspath(__file__))
    status = {'idle': None, 'written': 0}
    # (29/12, the tests in parallel) the port's own runs (port.py: no PCSX2, no build of their own beyond the build
    # check, each in its own run folder) PARALLEL at a time; every other request (PCSX2's, a build, a comparison) alone,
    # once nothing else runs. In order: a request waits for the ones before it that it cannot run beside.
    import threading
    running = {}  # name -> (thread, parallel)
    slots = {}  # name -> its slot (BENCH_SLOT)

    def parallel(name):
        try:
            line = open(os.path.join(QUEUE, name + '.cmd'), encoding='utf-8').read().strip().splitlines()
        except OSError:
            return False
        argv, _ = parse(line[0] if line else '')
        # (01/01/2027, several tests at once) replay.py's tests too: each its own folders (BENCH_TEST), PCSX2 and the
        # game's install taken one at a time by their locks (bench_lock); a recording made (--record, --pcsx2-record)
        # alone
        tool = os.path.basename(argv[1]) if argv else ''
        return tool in ('port.py', 'replay.py') and '--record' not in argv and '--pcsx2-record' not in argv

    try:
        while True:
            for n in [n for n, (t, _) in running.items() if not t.is_alive()]:
                del running[n]
                slots.pop(n, None)
                write_status(status)
            stop_ = os.path.join(QUEUE, 'stop')
            if not running and os.path.exists(stop_):
                os.remove(stop_)  # an empty queue/stop: every request it stopped is gone
            names = sorted(f[:-len('.cmd')] for f in os.listdir(QUEUE) if f.endswith('.cmd'))
            started = False
            # (01/01/2027) the queue's own file changed (a new bench deployed): started again by itself once nothing
            # runs, nobody to restart it by hand
            if not running and os.path.getmtime(os.path.abspath(__file__)) != own_mtime:
                say('the queue updated: started again')
                lock.close()
                os.execv(sys.executable, [sys.executable, os.path.abspath(__file__)])
            if os.path.exists(os.path.join(QUEUE, 'stop')) and running:
                names = []  # (01/01/2027) nothing new started while queue/stop stops the requests running
            if names:
                status['idle'] = None
                name = names[0]
                par = parallel(name)
                alone = not running
                fits = par and len(running) < PARALLEL and all(p for _, p in running.values())
                if alone or fits:
                    used = {slots.get(n) for n in running}
                    slot = next(k for k in range(PARALLEL + 1) if k not in used)
                    slots[name] = slot
                    t = threading.Thread(target=run, args=(name, slot), daemon=True)
                    running[name] = (t, par)
                    t.start()
                    started = True
                    time.sleep(1)  # its .cmd renamed .running before the folder is read again
            elif not running:
                if status['idle'] is None:
                    status['idle'] = time.time()
            if time.time() - status['written'] > 60:
                write_status(status)
                status['written'] = time.time()
            if not started:
                time.sleep(POLL)
    except KeyboardInterrupt:
        say('stopped')


if __name__ == '__main__':
    main()
