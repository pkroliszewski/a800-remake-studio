"""Generate offline player information from the exact texts in the build."""
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
REPO = "https://github.com/pkroliszewski/a800-remake-studio"
AUTHOR = "Przemysław Króliszewski"


def build(platform, dest):
    version = (ROOT / 'VERSION').read_text().strip()
    major, minor, patch = map(int, version.split('.'))
    number = major * 10000 + minor * 100 + patch
    firmware = []
    for name in ('altirraos_800', 'altirraos_xl', 'altirra_5200_os', 'altirra_basic'):
        path = ROOT / 'vendor/atari800/roms' / (name + '.c')
        header, end, _ = path.read_text().partition('*/')
        if not end or 'Copyright' not in header or 'Avery Lee' not in header:
            raise ValueError(f'Missing firmware notice in {name}')
        firmware.append(header + end)
    (dest / 'Altirra.txt').write_text('\n\n'.join(firmware) + '\n', encoding='utf-8')
    components = [
        ('A800 Remake Studio · GNU GPL 3.0', 'LICENSE'),
        ('Atari800 7.3.1 · GNU GPL 2.0 text', 'COPYING'),
        ('Atari800 · Contributors', 'CREDITS'),
        ('Altirra · Replacement firmware', 'Altirra.txt'),
    ]
    overview = "A800 Remake Studio uses modified Atari800 7.3.1 sources. Changes include CPU observation, ANTIC and GTIA integration, input and SDL presentation. Individual source headers retain their original terms, including GPL-2.0-or-later notices. Altirra replacement firmware is by Avery Lee."
    if platform == 'macos':
        overview += "\n\nThis player uses SDL2-compat, SDL3, libpng and the LAME MP3 encoding library. LAME project — https://lame.sourceforge.io/"
        components.extend([
            ('SDL2-compat', 'sdl2-compat-LICENSE.txt'),
            ('SDL3', 'sdl3-LICENSE.txt'),
            ('libpng', 'libpng-LICENSE'),
            ('LAME · GNU Library GPL 2.0', 'lame-COPYING'),
            ('LAME · Acknowledgment', 'lame-LICENSE'),
        ])
    elif platform == 'android':
        overview += '\n\nThis player uses SDL2 and libpng.'
        components.extend([('SDL2', 'SDL.txt'), ('libpng', 'PNG.txt')])
    else:
        raise ValueError('Unknown platform')
    (dest / 'Components.txt').write_text(overview, encoding='utf-8')
    components.insert(0, ('Component overview', 'Components.txt'))
    for _, name in components:
        if not (dest / name).read_text(encoding='utf-8').strip():
            raise ValueError(f'Empty notice in {name}')
    info = {
        'version': version, 'build': number, 'author': AUTHOR,
        'motto': 'The games you remember. The way you imagined them.',
        'about': 'The original game runs on an emulated 6502. A800 Remake Studio observes its graphics and memory, then draws replacement artwork while the original program controls the action.\n\nYou must provide your own ROM. No game ROM is included.\n\nAn independent project with no official affiliation with Atari. Distributed under GNU GPL 3.0, without warranty.',
        'credits': f'Created by {AUTHOR}\n\nDesign, engineering and artwork\n{AUTHOR}\n\nEmulator and firmware\nThanks to the Atari800 development team and to Avery Lee for the Altirra replacement firmware. See the component notices for individual credits.\n\nFounding Sponsors\nThank you for supporting development. The public roll is maintained in the Sponsors Hall of Fame.\n\nSpecial Greetings\nTo everyone who saw an entire world in a handful of pixels. Greetings from the 6502!',
        'artwork': f'Built-in artwork by {AUTHOR}. See each artwork package for credits and license terms. The original games and trademarks belong to their respective owners. You must provide your own ROM. No game ROM is included.',
        'components': [{'title': title, 'file': name} for title, name in components],
        'repo': REPO, 'support': 'https://github.com/sponsors/pkroliszewski/',
        'hall': REPO + '/blob/main/SPONSORS.md',
        'source': f'A800RS-{version}-source.zip',
    }
    (dest / 'StudioInfo.json').write_text(json.dumps(info, ensure_ascii=False), encoding='utf-8')
    return number


if __name__ == '__main__':
    print(build(sys.argv[1], Path(sys.argv[2])))
