"""(01/01/2027, Harry) The console's language, the bench's own setting, the same for every game: English by default,
French when asked (--language fr). Each recording keeps the language it was made in (records/NAME/language.txt), and
every run of it uses that one; the recordings made before this file (all made with the console in French) are French.

The language is the console's: the NVM beside the bench's BIOS (<bench>/bios/*.NVM), read by PCSX2 and by the port's
IOP alike (the OSD settings, the second configuration block at 0x2B0, the language the low 5 bits of its byte 0x11:
replay.py console_language_check). The bench writes those 5 bits there before a run, nothing else of the file. A port
that also takes the language as its own variable gets it through "{language}" in its [port.env] (port.py).
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
BIOS_DIR = os.path.join(HERE, 'bios')
CODES = {'en': 1, 'fr': 2}   # the PS2's language numbers (0 Japanese, 1 English, 2 French...)
DEFAULT = 'en'
LEGACY = 'fr'                # the recordings made before 01/01/2027: the console was set to French
BLOCK = 0x2B0 + 0x11


def record_language(game, name, asked=None, new=False):
    """The language of the recording NAME (its language.txt; a new recording: the one asked, else English, written
    there; an older one without the file: French, written there)."""
    if not name:
        return asked or DEFAULT
    folder = os.path.join(os.path.dirname(game['path']), game['game']['key'], 'records', name)
    path = os.path.join(folder, 'language.txt')
    if os.path.isfile(path):
        lang = open(path).read().strip()
        if asked and asked != lang:
            raise SystemExit(f'the recording {name} was made in {lang}, not {asked}: --language {lang} or none')
        return lang
    older = os.path.isdir(folder) and any(f != 'language.txt' for f in os.listdir(folder))
    lang = LEGACY if older and not asked else (asked or DEFAULT)
    if not older and not new:
        return lang  # no such recording (yet): nothing written
    os.makedirs(folder, exist_ok=True)
    with open(path, 'w') as f:
        f.write(lang + '\n')
    return lang


def apply(lang):
    """The console set to LANG: the NVM's language bits (every NVM in <bench>/bios), BENCH_LANGUAGE for the port."""
    if lang not in CODES:
        raise SystemExit(f'--language: {lang}? one of {", ".join(CODES)}')
    code = CODES[lang]
    for name in sorted(os.listdir(BIOS_DIR)) if os.path.isdir(BIOS_DIR) else []:
        if not name.upper().endswith('.NVM'):
            continue
        path = os.path.join(BIOS_DIR, name)
        data = bytearray(open(path, 'rb').read())
        if len(data) > BLOCK and data[BLOCK] & 0x1F != code:
            data[BLOCK] = (data[BLOCK] & 0xE0) | code
            with open(path + '.part', 'wb') as f:
                f.write(data)
            os.replace(path + '.part', path)
    os.environ['BENCH_LANGUAGE'] = lang
    return lang


def for_record(game, name, asked=None, new=False):
    """The recording's language found (record_language) and set (apply); a line for the report."""
    lang = apply(record_language(game, name, asked, new))
    return f'the console\'s language: {lang}' + (f' (the recording {name}\'s)' if name else '')
