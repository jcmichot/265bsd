"""Encode the Applesoft subset used by the bundled graphics examples."""
import re
import struct

TOKENS = {
    'INPUT': 0x84, 'DIM': 0x86, 'VLIN': 0x8f, 'IF': 0xad,
    'THEN': 0xc4, 'AND': 0xcd, 'OR': 0xce, '>': 0xcf, '<': 0xd1,
    'ABS': 0xd4, 'SQR': 0xda, 'PEEK': 0xe2, 'VAL': 0xe5, 'MID$': 0xea,
    'END': 0x80, 'FOR': 0x81, 'NEXT': 0x82, 'GR': 0x88, 'TEXT': 0x89,
    'HGR2': 0x90, 'HGR': 0x91, 'HCOLOR=': 0x92, 'HPLOT': 0x93,
    'HTAB': 0x96, 'HOME': 0x97, 'VTAB': 0xa2, 'COLOR=': 0xa0,
    'PLOT': 0x8d, 'HLIN': 0x8e, 'GOTO': 0xab, 'GOSUB': 0xb0,
    'RETURN': 0xb1, 'REM': 0xb2, 'PRINT': 0xba, 'GET': 0xbe,
    'TO': 0xc1, 'AT': 0xc5, 'STEP': 0xc7, '+': 0xc8, '-': 0xc9,
    '*': 0xca, '/': 0xcb, '=': 0xd0, 'INT': 0xd3, 'RND': 0xdb,
    'COS': 0xde, 'SIN': 0xdf,
}


def encode(source):
    data = bytearray()
    last = -1
    for line in source.read_text(encoding="ascii").splitlines():
        number, text = line.split(' ', 1)
        if not last < int(number) <= 63999:
            raise ValueError(line)
        last = int(number)
        body = bytearray()
        while text:
            text = text.lstrip()
            if not text:
                break
            if text.startswith('"'):
                end = text.index('"', 1) + 1
                body.extend(text[:end].encode())
                text = text[end:]
                continue
            word = next((w for w in TOKENS if text.startswith(w)), None)
            if word is None:
                if re.match('[A-Z]{2}', text):
                    raise ValueError(text)
                body.append(ord(text[0]))
                text = text[1:]
                continue
            body.append(TOKENS[word])
            text = text[len(word):]
            if word == 'REM':
                body.extend(text.encode())
                break
        data.extend(struct.pack('<HH', 0x801 + len(data) + len(body) + 5, last))
        data.extend(body)
        data.append(0)
    return bytes(data) + b'\0\0'
