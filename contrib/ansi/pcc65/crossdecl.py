"""Generate disposable cc65 input. Never install this tree on V7.

cc65 rejects old-style definitions after forward declarations. Recover
the exact byte widths from the K&R definitions for these functions only.
"""
import re
from pathlib import Path

root = Path('out/cross')
for folder in ('x80', 'pcc65'):
    (root / folder).mkdir(parents=True, exist_ok=True)
(root / 'x80/lib.h').write_text('#include "../../../x80/lib.h"\n')

paths = ('x80/pcc.c', 'x80/pcc1.c', 'x80/pcc16.c', 'x80/pccg16.c', 'x80/pccpack.c', 'x80/pcc2.c', 'x80/pccw.c',
         'x80/pccx.c', 'x80/pcctypes.c', 'x80/pccrec.c', 'x80/pccframe.c', 'x80/pccpass.h', 'x80/cc.c', 'x80/macros162.h', 'pcc65/front.c',
         'pcc65/back.c', 'pcc65/target.h', 'pcc65/tree.h',
         'pcc65/large.h', 'pcc65/pages.h', 'pcc65/grammar.h')
sources = {path: Path(path).read_text() for path in paths}

# A declaration can be in a separate header, e.g. expand in macros162.h.
for name in ('gen', 'helper', 'lower', 'expand'):
    pattern = re.compile(r'\b' + name + r'\(([^)]+)\)\n((?:[\w *]+;\n)+){', re.M)
    # Ignore the return type and retain it unchanged in both places.
    matches = [(path, m) for path, text in sources.items()
               for m in pattern.finditer(text)]
    if len(matches) != 1:
        raise ValueError('Expected exactly one definition of ' + name)
    path, match = matches[0]
    params = match[2].rstrip(';\n').split(';\n')
    if [p.strip() for p in match[1].split(',')] != [p.split()[-1].lstrip('*') for p in params]:
        raise ValueError('Parameter order changed for ' + name)
    signature = name + '(' + ', '.join(params) + ')'
    sources[path] = sources[path].replace(match[0], signature + '\n{')
    for key in sources:
        sources[key] = sources[key].replace(name + '();', signature + ';')

# The flow module expects a pointer in AX. Place parser tables in RODATA.
for path, text in sources.items():
    text = text.replace('typedef int (*Pass)();', 'typedef int (*Pass)(void *);')
    if path == 'pcc65/grammar.h':
        text = text.replace('static ', 'static const ')
    if path == 'pcc65/front.c':
        text = re.sub(r'static (char \*keywords|u8 values|u8 codes)\[', r'static const \1[', text)
    (root / path).write_text(text)
