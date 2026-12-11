"""The bench's game settings (games/<game>.toml) and its folders: what every script of the bench reads first."""
import os
import sys
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
GAMES = os.path.join(HERE, 'games')


def add_argument(parser):
    parser.add_argument('--game', help='the game\'s settings (a games/*.toml file, or its name: "sc3_pal"); '
                                       'default: the only one in games/')


def load(name=None):
    """The game's settings, with its paths expanded and its folders (runs, results) made."""
    if name and os.path.isfile(name):
        path = name
    elif name:
        path = os.path.join(GAMES, name if name.endswith('.toml') else name + '.toml')
    else:
        found = sorted(f for f in os.listdir(GAMES) if f.endswith('.toml')) if os.path.isdir(GAMES) else []
        if len(found) != 1:
            raise SystemExit(f'give the game with --game (found in {GAMES}: {", ".join(found) or "none"})')
        path = os.path.join(GAMES, found[0])
    if not os.path.isfile(path):
        raise SystemExit(f'no game settings: {path}')
    with open(path, 'rb') as f:
        game = tomllib.load(f)
    for section, keys in (('game', ('name', 'key', 'serial')), ('anchors', ('frame', 'scene')),
                          ('port', ('program', 'scene_log'))):
        for key in keys:
            if key not in game.get(section, {}):
                raise SystemExit(f'{path}: [{section}] {key} missing')
    if 'iso' in game.get('pcsx2', {}):
        game['pcsx2']['iso'] = os.path.expanduser(game['pcsx2']['iso'])
    # The card both runs start from when none is given (--card): [bench] card, relative to the bench's folder.
    card = game.get('bench', {}).get('card', '')
    game['card'] = os.path.join(HERE, os.path.expanduser(card)) if card else None
    game['path'] = path
    key = game['game']['key']
    game['runs'] = os.path.join(HERE, 'runs', key)
    game['results'] = os.path.join(HERE, 'results', key)
    os.makedirs(game['results'], exist_ok=True)
    return game


def memcard():
    """tools/memcard/ps2_memcard.py (beside this folder in the engine, or beside the scripts in a copy)."""
    for folder in (os.path.join(HERE, '..', 'memcard'), HERE):
        if os.path.isfile(os.path.join(folder, 'ps2_memcard.py')):
            sys.path.insert(0, os.path.abspath(folder))
            import ps2_memcard
            return ps2_memcard
    raise SystemExit('ps2_memcard.py not found (tools/memcard)')


def card_saves(source, memcard_module):
    """A card's saves: none, a .ps2 card's, or a port card folder's (its mc0 or itself)."""
    if not source:
        return []
    if os.path.isdir(source):
        inner = os.path.join(source, 'mc0') if os.path.isdir(os.path.join(source, 'mc0')) else source
        return memcard_module.read_folder(inner)
    saves, _ = memcard_module.read_card(source)
    return saves
