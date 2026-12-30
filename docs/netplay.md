# Online co-op (netplay)

**Experimental.** The settings window's Online co-op tab says so first, in gold.

Two to four players, each on their own machine running the same game, play together over the internet. It is
**delay-based lockstep**: the only thing on the wire is the controllers. Every game runs the same frames, in the same
order, from the same saved state, so all stay identical for as long as they are fed the same inputs. It is for games that already have local
two-player play; a one-player game gets a second player from its own port (see "Ports" below), the engine adds no
generic split controller.

- Off by default. Nothing opens a socket until a player starts a session (the Online co-op tab in the settings window,
  F2, or the `--net-host` / `--net-join` options of a headless run).
- A host and one to three guests (`NetplayOptions::maxPlayers`, 2 by default: a port says 4 when its game takes four), IPv4,
  the same platform and the same build. A star: every guest talks to the host only, and the host relays every player's
  inputs to the others. The guests join with the host's **invite code** (nothing to set up on a router: see "Invite
  codes"), or with `address:port` when the host forwarded a UDP port.
- No rollback. The games wait for each other, so a bad connection stalls the game (it never drifts).

Code: `runtime/net/` (`bozo_net`: the transport and session, no game, no host) and `net/lockstep.cpp`
(`bozo_netplay`: the glue to `host::FreeHost`). Headers in `runtime/include/bozo/net/`.

## How a session runs

```
host                                         guest
 Listening  <------- Hello (build, slot) ---- Connecting
 checks the builds --- Accept / Refuse ------>
 safe point: save the state, compress it
            ----- StateOffer, StateChunk ---->
            <---- StateAck (window, bitmap) --
                                              safe point: load the state
            <---- StateAck(done) / Input -----
 both: beginEpoch(frame)  ------------------- both: beginEpoch(frame)
 every frame end: publish the pad `delay` frames ahead, wait for the other player's input for this frame
 every `hashInterval` frames: hash EE RAM (+ named sections), compare
```

### Input delay and the stall

At each game frame end (`FreeHost::endFrame` calls `SyncHooks::frameEnded`) each side:

1. reads its own controller *now* and publishes it for frame `F + delay` (sent at once, also kept in a 256 frame ring),
2. waits until the input of **every** player for frame `F` is in the ring (`Session::waitFrame`). A guest gets the other
   guests' inputs through the host, so it can be at most `delay` frames ahead of the host.

The first `delay` frames of an epoch are neutral on every machine, so nothing has to arrive for them. While the other
player's input is missing the game thread sleeps on a condition variable (15 ms slices, so a stop request is seen),
it never spins. `NetInput` (a `libs::PadInput`) is what the game reads: the queue's entry for every player of the
epoch, a disconnected neutral pad for the other slots. A player's slot is always *connected*, so pad slot 2 reads even if
the game never polled it.

Default delay: 3 frames (50 ms), 1-15 in the settings. The host's value is used by both.

### The wire

UDP datagrams of at most 1200 bytes, little-endian, a 10 byte header: magic `0xB07E`, protocol version, type, session id (the
host's random number; stale or foreign packets are dropped), epoch (counts state transfers).

| Type | Direction | Body |
| --- | --- | --- |
| `Hello` | guest to host | build id, wanted pad slot, a name; repeated every 300 ms for 12 s |
| `Accept` | host to guest | build id, slots, delay, hash interval, players so far |
| `Refuse` | host to guest | build id and why (shown to the guest) |
| `Input` | both | link clock for the round trip, an `ack` per player taken from the peer (the first frame not yet held), then a block per player given to it: a guest sends its own, the host every player's but the receiver's (the frames from the peer's ack on, up to 64, pressures only when the buttons do not give them; the blocks share the datagram), up to 4 hashes. It is also the keepalive (every 100 ms) and is repeated every 12 ms while the peer lacks frames. |
| `StateOffer` | host to guest | sizes, chunk count, xxh64 of the packed bytes, the frame, the epoch's players (a bit per slot) |
| `StateChunk` | host to guest | one chunk of 1024 bytes |
| `StateAck` | guest to host | `base` and a 64 bit bitmap of the chunks held; `done` when loaded; `attempt` counts the guest's fresh starts (every chunk came, the checksum was wrong): the host sends them all again, and after three the guest gives up |
| `StateFail` | guest to host | the state did not load, why |
| `Resync` | guest to host | send the state again (a desync the guest found) |
| `Bye` | both | the session ends, why |
| `Alive` | both | an empty text: sent every 100 ms to a peer no inputs are exchanged with yet, so a machine that waits long for its safe moment (a movie, a load) is not taken for gone (10 s without a packet) |

Every packet carries what the peer is missing, so a lost datagram costs the next 12 ms retransmission, not a protocol
round trip. Reordered and duplicated packets are harmless (frames are keyed by number; duplicates are ignored). A bad
packet (wrong magic, short, counts out of bounds) is dropped and counted, never trusted. The state is compressed (an
LZ4-style block coder, `net/lz.cpp`, bounds checked), sent in a window with acknowledgements and rate limited
(4 MB/s by default so it does not starve the inputs of the first frames); a state of about 33 MB compresses to a few
MB. The receiver checks the checksum before loading.

### Handshake: who may play

`Hello` and `Accept` carry a `BuildId`; the host checks it and refuses with a reason when any part differs:

| Part | Where from |
| --- | --- |
| protocol | `kProtocol` |
| game tag | `FreeOptions::gameTag` |
| engine version | `BOZO_ENGINE_VERSION` (the CMake project version) |
| port version | `NetplayOptions::portVersion` |
| platform | `windows-x64`, `linux-x64` ... (version 1 plays only the same one) |
| build hash | `NetplayOptions::buildHash`, by default the hash of the running executable |
| frame rate | the cap the game is held to (`NetplayOptions::frameRate`, 60) |

The message names both sides, for example `different port versions (host 1.2, guest 1.3)`.

### Epochs: starting, repairing, loading

Every time the host gives the guests a state a new **epoch** begins; every guest takes the same state, and the
offer names the epoch's players, so every machine plays exactly those slots from its first frame: the host takes its state at a safe point
(`FreeHost::captureState`), the guest loads it at its own safe point (`restoreState`, which keeps a backup and restores it
on failure), both call `beginEpoch(frame)` and go on from that frame with the input queue reset. The same path serves
the first join, a later guest joining (the guests already playing take the state too), a guest leaving while others stay
(they go on from a state without it: only that way does its input end at the same frame everywhere), a desync repair, the
*Resync* button and the host's F7 (a state load by the host is offered to the guests as a new epoch). A guest who leaves
while playing first has its last inputs played (the host keeps relaying what it sent); the new epoch starts at the first
frame it lacks, so every machine runs the same frames. A guest who joins or leaves while a state is on its way makes
the host give it again (`Session::Delivery::Restart`). The host leaving ends the
session for everyone; the last guest leaving ends it as with two players (the frames whose inputs arrived still play).
Packets of an older epoch are ignored. A machine that cannot save or load at a safe point (a movie is playing) plays on and
asks again at every safe point, for as long as it takes. The state is the whole save state of `docs/save-states.md`, so
it works for a guest that has only just started its process (a state loads in a new process), and it is read as an
untrusted file is ("A file is not trusted" there).

Start a session **before** the game's player selection: the second player's pad exists from the epoch's start, a game
that already decided "one player" does not look again.

### Desync detection

Every `hashInterval` frames (60 by default; at least 8) every machine hashes EE RAM plus scratchpad (xxh64) and the bytes of
the sections the port names (`NetplayOptions::hashSections`) at the first safe point after the frame end, and put the
newest hashes in their `Input` packets until the peer has acknowledged them. The host compares
its hashes with every guest's, a guest with the host's. A difference is reported as
`Desync at frame N: EE RAM differ ...` (naming what differs); the host then resends its state (a new epoch, to every
guest), a guest sends `Resync` (the host answers at most every 2 s). *Repair automatically* can be turned off in the tab, the *Resync*
button repairs by hand.

State a port keeps outside EE RAM and outside a section (a native generator's position, a host-side random stream) goes in
`NetplayOptions::portDigest`: a number the port computes from it, mixed into the sections' hash at every hash, so a
difference there is reported at once instead of when it first reaches EE RAM (VP2S's load-placement seed reached it
about 60 frames later).

Only name a section whose serialized bytes are **canonical**: the same on two machines that hold the same game state
(no padding bytes of a struct written raw, no `unordered_map` walked in its bucket order, no pointers or host
timestamps). A section that is not canonical reports desyncs that are not (the repair then repeats). EE RAM alone is
always safe and is the default.

## Rules while a session is live

`bozo::net::live()` (`bozo/net/rules.h`, header only) is true from the first epoch to the end. While it is:

| Rule | How |
| --- | --- |
| No fast forward, no unlimited frame rate, no frame advance | `FramePacer::frameEnd` runs at speed 100 and holds a cap of 60 when the cap is 0; the window ignores the bindings |
| No pause, no pause in the background | `FramePacer` ignores the hold, the window's Pause key says so |
| No interpolation that affects the simulation | the renderer's frame interpolation only draws extra pictures between two game frames; the game never sees it |
| No cheats | the settings window leaves a tab named `Cheats` out of `ui::tabs()`; a port's own cheat code checks `net::live()` |
| No host time in the game's state | `FreeHost::setLockstep(true)`, see "Determinism" |
| F5 / F7 only as a synchronised host action | the guest's F5 and F7 do nothing (`net::guest()`); the host's F7 becomes a new epoch |
| Memory cards: the session runs on a virtual copy of the host's cards | see below |

### Memory cards

When the session goes live both machines replace their cards by a **virtual copy in memory** (`McState::makeVirtual`): the
host's card folder is read into the copy (the guest's cards come in the host's state), the game saves into the
copy, and **no real card is written** while the session lasts. The guest's own cards are untouched. When the session ends the
copy of the session is written to `<cardFolder>/netplay/<date-time>/mc0, mc1` (`Lockstep::exportCards`), as folders
of saves the player can copy into a card folder; also when it ends while a state is on its way. Then the player's own
cards come back (`McState::makeReal`), read again from their folder: to the game the card was changed for another, its open
files are closed, and **what it saves from then on is written to the player's real card**. No session save is put on a real
card by the engine. While a machine still waits for the safe moment of its first state, its game is not in the session yet
and saves to its own cards.

## Determinism

The simulation of a free-host game is a function of the game, its inputs and the dispatcher's own clock; in real-time mode
(a window) several host clocks leak in for pacing. `FreeHost::setLockstep(true)` cuts every one of them for the length
of a session (and restores them after). What was found, and what is done about each:

| Source | Where | In a session |
| --- | --- | --- |
| host steady clock for timer / alarm / delay deadlines | `libs/timer.cpp` (`Libraries::timers.hostClock`) | off |
| IOP clock held to the host clock for sound | `SndDriver::syncClock` (`snd.realTimeClock`) | off |
| EE clock charged for host lag | `FreeHost::endFrame` (`FreeOptions::hostTimeClock`) | skipped |
| the console's date and time | `sceCdReadClock` (`cd.hostClock`), compiled libraries | off (the fixed date) |
| the sound watcher thread stepping the sound engine at host-timed moments | `FreeHost::watchdog`, `stallSound` | off |
| real-time frame step | `FramePacer`, `det::enabled()` | det mode on (`FreeHost::deterministic()`) |
| host-timed behaviour inside a port (frame pacing, GPU depth timing, cheats) | the port's `det::enabled()` checks | on, through det mode |
| `rand` / `srand` | `libc.cpp` | already a deterministic LCG |
| card image import time, movie timing log, texture upscale timers, picture age, pad latency measure | presentation, debug, benchmark | cannot reach the game's state |
| host threads: sound watcher (above), the mixer's mutex, the window thread | | the mixer and the window never write guest state |

What the engine cannot see: a port's own code that reads a host clock, a file or a thread's timing into the game. A port
checks `bozo::det::enabled()` (on during a session) or `net::live()` for any such thing, and keeps all state the
simulation depends on in guest memory or in a saved section.

## Ports

### Hooking a free-host port in (headless or windowed)

```cpp
bozo::net::NetplayOptions options;
options.gameTag = opt.gameTag;              // FreeOptions::gameTag
options.portVersion = "1.4.0";              // the port's own version: both sides must match
options.hashSections = {};                  // the port's canonical sections, or none (EE RAM is always hashed)
options.cardFolder = cardDirectory;         // where the session's memory cards are written
options.notify = [](const std::string &s) { bozo::app::notify(s); };
// While the session holds the game (a state on its way, another player's inputs late), the picture dimmed with a line
// (0.7.73+, #ifdef BOZO_NET_WAITING): shown only after 0.2 s.
options.waiting = [](const char *text) { bozo::app::showWaiting(text); };
bozo::net::Lockstep lockstep(host, options); // sets host.sync

// a window: the settings window's Online co-op tab
bozo::net::registerNetplayTab(lockstep);    // bozo_netplay_ui (built with the window)

// a headless program: the command line
bozo::net::CommandLine net;                 // net.consume(arg, value) from the argument loop
...
net.start(lockstep, error);                 // before host.run()
host.run();
lockstep.finish();                          // lets the other side take the last inputs, then leaves
```

A port that has host-timed code checks `bozo::net::live()` before it changes what the game computes (a cheat, a debug key,
a speed option); a port's cheat tab is named `Cheats` so the window hides it, or checks `net::live()` itself.

### A one-player game that wants a second player

The engine gives the port the second player's input, the port's override (or native code) uses it:

```cpp
#include "bozo/net/rules.h"

// in an override of the game's pad polling for the second player:
const int remote = bozo::net::remotePlayer();               // 0-3, -1 outside a session
const bozo::libs::PadInputState pad = libraries().pad.peek(remote, libraries().framesEnded);
```

`PadState::peek(player, frame)` reads a player's input from the pad source without any `scePadPortOpen` or poll by the game;
the value is the same on every machine at every frame. Pad slot 2 (player 2) is connected, and its input routed to the
remote player, whether or not the game ever opened port 2. In a session the *host* defaults to slot 0 and a *guest* asks for
slot 1; the host gives a guest the slot it asks for when it is free, else the lowest free one (the tab and `--net-slot`
choose; 0-3, with the multitap).

With more than two players (`NetplayOptions::maxPlayers = 4`), `net::playerMask()` holds every player's slot (a bit each),
`net::playerCount()` their number and `net::localPlayer()` this machine's slot: the same on every machine from the first
frame of an epoch, so a port that hands parts of the game to players reads them each frame. A player who leaves (or
joins) starts a new epoch, so the mask changes at the same frame everywhere; a port that numbers its players 1..n takes
the slots in order (a guest leaving from the middle shifts the later ones down).

## Command line (headless programs)

| Option | |
| --- | --- |
| `--net-host [port]` | host a session on this UDP port (7777) |
| `--net-join addr` | join the host at `ip:port` or `name:port` |
| `--net-delay n` | input delay in frames (3) |
| `--net-slot n` | the pad slot to play (host 0, guest 1) |
| `--net-hash n` | frames between state hashes (60) |
| `--net-hold` | hold the game at its first frame end until the session is on (for runs that must start together) |
| `--net-players n` | with `--net-hold`, the host holds until `n` players (itself included) are in, so all start at one frame |
| `--net-loss p[,r]` | test: drop p% of this side's datagrams and delay r% (also `BOZO_NET_TEST_LOSS=p,r`) |
| `--net-corrupt n` | test: this machine flips a byte of EE RAM at frame n (the detector must find it) |

## Tests

- `bozo-net-tests` (`tests/net/net_tests.cpp`): wire round trips and every kind of malformed packet, the compressor, the input
  buffer and its stall rule, the state transfer under 30% loss, two `Session`s on loopback sockets (handshake, refusal,
  inputs under 25% loss and 15% reordering, the stall and its abort, hashes and a desync, a 4 MB state), three and four
  `Session`s (every machine sees every player's exact inputs, relayed, also under 20% loss; a guest leaving and the others
  going on from a new epoch without it; a fifth player and a third in a two-player session refused; a guest leaving
  during a transfer restarts it), `NetInput`.
- `net_loopback` (`tests/net/loopback_test.py`): two headless instances of a tiny test game (`loopback_fixture.py`,
  recompiled at build time) host and join over 127.0.0.1 with different scripted pads; their EE RAM must be identical,
  on a clean link, with 20% loss and reordering, with a long delay, with a deliberate desync (found and repaired), the
  guest starting first, and a guest of another build is refused.

## Invite codes

The host's tab shows a code like `4817263-guitarist-revenge`; the others type it in Join. No address, no forwarded
port. `bozo::net::Invite` (`runtime/net/invite.cpp`) drives wyrmyon's UDP bridge (MarcDownHQ/wyrmyon, `crates/link-udp`,
MIT), a shared library beside the program (`wyrmyon_link_udp.dll`, `libwyrmyon_link_udp.so`) loaded the first time a
code is asked for:

- The two sides meet on the public magic-wormhole mailbox (`relay.magic-wormhole.io`, appid
  `github.com/TheBozos/BozoEngine/netplay`, offer `bozo-netplay-v1:<gameTag>`, so a code of another game is refused) and
  agree on a key with SPAKE2: only who has the code gets in. The host retires its code after three wrong guesses.
- They then connect over iroh (QUIC): directly through both routers (hole punching) when they let it, through one of
  n0's public relays when not, and iroh keeps trying to go direct. Encrypted and authenticated either way.
- The Session does not change: the host's listens on a free loopback port the bridge feeds (`HostSettings::invite`),
  each guest's talks to a loopback port its bridge opens (`JoinSettings::address` holds the code; the join starts once
  the bridge is linked). Datagrams cross unchanged, as iroh datagrams (unreliable, never held behind a lost one), or as
  a reliable message when bigger than the path takes.
- Ports ship the library with `bozo_add_invites(<target>)` (`runtime/CMakeLists.txt`): CMake fetches the prebuilt bridge
  pinned by URL and SHA-256 (a `wyrmyon-<commit>` pre-release of this repository, built by
  `.github/workflows/wyrmyon.yml`) and copies it beside the target. `BOZO_INVITES=OFF` leaves it out; without it, the tab
  says invite codes are unavailable and address play still works.
- `--net-invite [file]` hosts with a code (written to `file`, else printed); `--net-join <code>` joins with one.

## Limits of version 1

- **Join only people you trust.** The host's state is loaded into the guest's game, and the host decides the delay and
  the hash interval. The state is data (the guest's code is its own recompiled game, nothing of the host's is run),
  bounds are checked everywhere it is read, and the memory cards are written only below the session's folder. With an
  invite code the session is encrypted and only who has the code joins; with an address it is not authenticated or
  encrypted, and anyone who can reach the port can try to join the host.

- Four machines at most, in a star around the host: a guest's inputs reach the other guests through the host (one more
  hop of latency for them), and the host's upload carries every player's inputs to every guest.
- A join or a guest leaving resends the whole state to every guest (a few MB each) and every game waits for it.
- Same platform, same build, same executable.
- IPv4 only by address; NAT traversal only with an invite code (it depends on the public mailbox and relays being up).
- A connection that stalls stops both games; there is no rollback.
- A game that has already decided "one player" before the session starts stays one player.
- A game that never returns to the dispatcher's loop (no blocking call, no event) never reaches the safe point where the
  state is taken. Real games block every frame.
