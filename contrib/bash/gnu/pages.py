"""Move immutable GNU parser tables into word-addressed MP1 pages."""
from pathlib import Path
import re
import struct
import sys

def extract(source, output):
    text = source.read_text('latin1')
    data = bytearray()
    tables = ('translate', 'r1', 'r2', 'defact', 'defgoto', 'pact',
              'pgoto', 'table', 'check')
    for suffix in tables:
        name = 'yy' + suffix
        pat = r'static const (?:short|char) ' + name + r'\[\]\s*=\s*\{([^}]+)\};'
        match = re.search(pat, text)
        if not match:
            raise ValueError('Missing GNU table ' + name)
        values = [int(x) for x in match[1].split(',') if x.strip()]
        base = len(data) // 2
        data.extend(struct.pack('<' + 'h' * len(values), *values))
        text = text[:match.start()] + text[match.end():]
        text, count = re.subn(r'\b'+name+r'\[([^\]]+)\]',
            lambda m: 'mp_word(%du+(%s))' % (base, m[1]), text)
        if not count:
            raise ValueError('Unused table ' + name)
    source.write_text('extern int __fastcall__ mp_word(unsigned);\n'+text,'latin1')
    output.write_bytes(data)

def assembly(folder, first):
    data = (folder.parent/'parser.bin').read_bytes()
    lines = ['.export parser_base: absolute', f'parser_base = {first}']
    for i, start in enumerate(range(0,len(data),2048)):
        lines.append(f'.segment "MP{first+i}"')
        lines.extend('.byte '+','.join(map(str,data[j:j+16]))
                     for j in range(start,min(len(data),start+2048),16))
    return lines, (len(data)+2047)//2048

if __name__ == '__main__':
    extract(Path('y.tab.c'), Path(sys.argv[1]))
