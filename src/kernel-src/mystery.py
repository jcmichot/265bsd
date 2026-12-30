"""Install the supplied ProDOS edition alongside a relocated launch copy."""
from pathlib import Path
from struct import pack, unpack_from


def launch_copy(folder):
    # Keep DATA above HGR page one. Avoid 167 guest/host input transitions.
    lines = {}
    raw = (folder / 'MYSTERY').read_bytes()
    pos = 0
    while raw[pos:pos+2] != b'\0\0':
        link, number = unpack_from('<HH', raw, pos)
        end = raw.index(0, pos + 4)
        assert link == 0x801 + end + 1
        lines[number] = raw[pos+4:end]
        pos = end + 1
    intro = [
        'MYSTERY HOUSE - HI-RES ADVENTURE #1',
        'On-Line Systems, 1980',
        'Design by Roberta Williams',
        'Programming by Ken Williams',
        '',
        'Seven strangers share a Victorian',
        'mansion with you. Somewhere inside',
        'lies a treasure. A killer is loose.',
        'Explore each room and find the killer',
        'before you become the next victim.',
        '',
        'Use short commands such as LOOK.',
        'Press a key to begin.'
    ]
    for n, text in enumerate(intro, 1):
        lines[n] = b'\xba"' + text.encode('ascii') + b'"'
    lines[14] = b'\xbeK$'
    del lines[20]
    del lines[50]
    lines[60] = b'\x81I\xd01\xc1167:\x87M$(I):\x82I'
    words = (folder / 'WORDS').read_bytes().splitlines()
    assert len(words) == 167 and max(lines) < 10000
    for i, word in enumerate(words):
        lines[10000+i] = b'\x83' + word
    out = bytearray()
    for number, body in sorted(lines.items()):
        out.extend(pack('<HH', 0x4001 + len(out) + len(body) + 5, number))
        out.extend(body + b'\0')
    return out + b'\0\0'


def install_game(volume, demos):
    folder = Path('rootfs/usr/local/applesoft/mystery')
    game = volume.directory(demos, 'mystery')
    for name in ('STARTUP', 'MYSTERY', 'WORLD', 'WORDS'):
        volume.file(game, name, (folder / name).read_bytes(), 0o100444)
    volume.file(game, 'LAUNCH.BAS', launch_copy(folder), 0o100444)
    hgr = volume.directory(game, 'HGR')
    pictures = sorted((folder / 'HGR').glob('P*V*'))
    assert len(pictures) == 266
    for picture in pictures:
        assert picture.stat().st_size == 8192
        volume.file(hgr, picture.name, picture.read_bytes(), 0o100444)
