"""Netplay loopback test (docs/netplay.md): two headless instances of the tiny test game, one hosting and one joining
over UDP on 127.0.0.1, each fed its own scripted pad. Both must end on identical EE RAM, whatever the link does.

usage: loopback_test.py <bozo-net-loopback-guest> <guest.elf>
"""
import os
import pathlib
import random
import socket
import subprocess
import sys
import tempfile
import time
import unittest

EXE, ELF = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
BUTTONS = ['CROSS', 'CIRCLE', 'SQUARE', 'TRIANGLE', 'L1', 'R1', 'UP', 'DOWN', 'LEFT', 'RIGHT', 'START', 'SELECT']
FRAMES = 900


def script(seed, frames=FRAMES):
    rng = random.Random(seed)
    at, parts = 20, []
    while at < frames:
        parts.append('%d:%s/%d' % (at, rng.choice(BUTTONS), rng.randint(1, 9)))
        at += rng.randint(2, 30)
    return ','.join(parts)


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


class Loopback(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.dir.name)
        (self.root / 'p1.txt').write_text(script(1))
        (self.root / 'p2.txt').write_text(script(2))

    def tearDown(self):
        self.dir.cleanup()

    def start(self, name, script_name, extra, frames=FRAMES, hold=True):
        cmd = [EXE, '--elf', ELF, '--frames', str(frames), '--pad-script', str(self.root / script_name),
               '--dump-ram', str(self.root / (name + '.bin'))] + ['--net-hold'] * hold + extra
        with open(self.root / (name + '.log'), 'w') as out:
            return subprocess.Popen(cmd, stdout=out, stderr=subprocess.STDOUT, cwd=self.root)

    def log(self, name):
        return (self.root / (name + '.log')).read_text()

    def session(self, host_extra=(), guest_extra=(), expect_equal=True, timeout=90):
        port = free_port()
        host = self.start('host', 'p1.txt', ['--net-host', str(port)] + list(host_extra))
        guest = self.start('guest', 'p2.txt', ['--net-join', '127.0.0.1:%d' % port] + list(guest_extra))
        try:
            for p in (guest, host):
                p.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            self.fail('the session did not finish:\n--- host\n%s\n--- guest\n%s' % (self.log('host'), self.log('guest')))
        finally:
            for p in (host, guest):
                if p.poll() is None:
                    p.kill()
        self.assertEqual(host.returncode, 0, self.log('host'))
        self.assertEqual(guest.returncode, 0, self.log('guest'))
        h, g = (self.root / 'host.bin').read_bytes(), (self.root / 'guest.bin').read_bytes()
        if expect_equal:
            self.assertEqual(len(h), len(g))
            diff = [i for i in range(len(h)) if h[i] != g[i]]
            self.assertEqual(diff, [], 'EE RAM differs at %d bytes, the first at 0x%x\n--- host\n%s\n--- guest\n%s' %
                             (len(diff), diff[0] if diff else 0, self.log('host'), self.log('guest')))
        return h, g

    def test_two_instances_stay_identical(self):
        h, _ = self.session()
        self.assertIn('you are player 1', self.log('host'))
        self.assertIn('you are player 2', self.log('guest'))
        # Inputs reached the program: the hash it keeps is not what a run with no input gives.
        quiet = tempfile.NamedTemporaryFile(delete=False)
        quiet.close()
        subprocess.run([EXE, '--elf', ELF, '--frames', str(FRAMES), '--dump-ram', quiet.name], check=True, capture_output=True)
        self.assertNotEqual(pathlib.Path(quiet.name).read_bytes()[0x181000:0x181004], h[0x181000:0x181004])
        os.unlink(quiet.name)
        self.assertIn('0 desyncs', self.log('host'))

    def test_a_lossy_reordering_link(self):
        self.session(host_extra=['--net-loss', '20,10'], guest_extra=['--net-loss', '20,10'])

    def test_a_longer_delay(self):
        self.session(host_extra=['--net-delay', '8'])

    def test_a_guest_in_a_long_movie_still_joins(self):
        # Longer than a silent player is waited for (10 s).
        self.session(guest_extra=['--busy-ms', '13000'], host_extra=['--safe-late'])
        self.assertIn('Waiting for a safe moment to load', self.log('guest'))

    def test_a_host_in_a_long_movie_still_gives_its_state(self):
        self.session(host_extra=['--busy-ms', '13000'], guest_extra=['--safe-late'])
        self.assertIn('Waiting for a safe moment to send', self.log('host'))

    def test_a_desync_is_found_and_repaired(self):
        self.session(host_extra=['--net-hash', '30'], guest_extra=['--net-corrupt', '400'])
        text = self.log('host') + self.log('guest')
        self.assertIn('Desync at frame', text)
        self.assertNotIn(' 0 repairs', self.log('host'))

    def cards(self):
        """The two players' card folders, each with a save of its own; the options that use them."""
        options = []
        for name in ('host', 'guest'):
            card = self.root / (name + '-cards') / 'mc0'
            card.mkdir(parents=True)
            (card / (name.upper() + 'SAVE')).write_text(name)
            options.append(['--card-dir', str(card.parent), '--save-after', 'AFTER'])
        return options

    def check_cards(self):
        for name in ('host', 'guest'):
            folder = self.root / (name + '-cards')
            # The session's cards (the host's) were exported; the player's own came back, and take what is saved after.
            exported = sorted(p.name for p in folder.glob('netplay/*/mc0/*'))
            self.assertEqual(exported, ['HOSTSAVE'], self.log(name))
            self.assertEqual(sorted(p.name for p in (folder / 'mc0').iterdir()), sorted(['AFTER', name.upper() + 'SAVE']))
            self.assertEqual((folder / 'mc0' / (name.upper() + 'SAVE')).read_text(), name)
            self.assertEqual((folder / 'mc0' / 'AFTER').read_bytes(), bytes([1, 2, 3]))

    def test_the_players_own_cards_come_back(self):
        host, guest = self.cards()
        self.session(host_extra=host, guest_extra=guest)
        self.check_cards()

    def test_the_cards_of_a_session_that_ends_during_a_transfer(self):
        # The guest never reaches a safe moment for the repair's state: its game ends while the host still offers it.
        host, guest = self.cards()
        self.session(host_extra=host + ['--net-hash', '30', '--safe-late'], guest_extra=guest + ['--net-corrupt', '400', '--busy-from', '401'],
                     expect_equal=False)
        self.assertIn('Waiting for a safe moment to load', self.log('guest'))
        self.check_cards()

    def test_a_guest_that_waits_to_join_saves_to_its_own_cards(self):
        port = free_port()
        _, extra = self.cards()
        host = self.start('host', 'p1.txt', ['--net-host', str(port)])
        guest = self.start('guest', 'p2.txt', ['--net-join', '127.0.0.1:%d' % port, '--busy-from', '0'] + extra)
        try:
            guest.wait(timeout=60)
        finally:
            for p in (guest, host):
                p.kill()
                p.wait()
        self.assertIn('Waiting for a safe moment to load', self.log('guest'))
        self.assertNotIn('busy in lockstep', self.log('guest'), 'its game is its own, on its own cards')
        folder = self.root / 'guest-cards'
        self.assertFalse((folder / 'netplay').exists(), 'no session began: nothing to export')
        self.assertEqual(sorted(p.name for p in (folder / 'mc0').iterdir()), ['AFTER', 'GUESTSAVE'])

    def test_a_value_that_is_not_a_number_is_refused(self):
        for option, value in (('--net-delay', 'abc'), ('--net-host', '70000'), ('--net-corrupt', '12x'), ('--net-slot', '-1')):
            run = subprocess.run([EXE, '--elf', ELF, '--frames', '1', option, value], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 2, run.stderr)
            self.assertIn('%s takes a number' % option, run.stderr)

    def test_a_guest_of_another_build_is_refused(self):
        port = free_port()
        host = self.start('host', 'p1.txt', ['--net-host', str(port)])
        guest = self.start('guest', 'p2.txt', ['--net-join', '127.0.0.1:%d' % port, '--port-version', 'other-build'])
        try:
            guest.wait(timeout=60)
        finally:
            host.kill()
            host.wait()
        text = self.log('guest')
        self.assertIn('refused', text.lower())
        self.assertIn('other-build', text)
        self.assertNotIn('playing', self.log('host'))

    def refused_while_playing(self, hold):
        # The guest's game goes on long after: it must hear why at once, not when the game closes, and may join again.
        port = free_port()
        host = self.start('host', 'p1.txt', ['--net-host', str(port)])
        guest = self.start('guest', 'p2.txt', ['--net-join', '127.0.0.1:%d' % port, '--port-version', 'other-build',
                                               '--join-again'], frames=100000000, hold=hold)
        try:
            until, over = time.monotonic() + 20, 0
            while time.monotonic() < until and over < 2 and guest.poll() is None:
                time.sleep(0.05)
                over = self.log('guest').count('Online session over: The host refused the join')
            running = guest.poll() is None
        finally:
            for p in (guest, host):
                p.kill()
                p.wait()
        self.assertTrue(running, self.log('guest'))
        self.assertIn('join again: started', self.log('guest'))
        self.assertEqual(over, 2, self.log('guest'))
        self.assertNotIn('playing', self.log('host'))

    def test_a_refused_guest_is_told_while_its_game_runs(self):
        self.refused_while_playing(hold=False)

    def test_a_refused_guest_held_for_the_session_goes_on(self):
        self.refused_while_playing(hold=True)

    def test_the_guest_may_start_first(self):
        port = free_port()
        guest = self.start('guest', 'p2.txt', ['--net-join', '127.0.0.1:%d' % port])
        time.sleep(1.0)
        host = self.start('host', 'p1.txt', ['--net-host', str(port)])
        for p in (guest, host):
            p.wait(timeout=90)
        self.assertEqual(host.returncode, 0)
        self.assertEqual((self.root / 'host.bin').read_bytes(), (self.root / 'guest.bin').read_bytes())


if __name__ == '__main__':
    sys.argv[1:] = sys.argv[3:]
    unittest.main()
