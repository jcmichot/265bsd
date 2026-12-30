"""Coalesce immutable cc65 string literals across translation units."""
import re

literal = re.compile(r'^(L[0-9A-F]{4}):\n((?:\s*\.byte\s+\$[0-9A-F,\$]+\n)+)',re.M)
pool = {}

def fold(text):
    def replace(match):
        if not match[2].rstrip().endswith('$00'):
            return match[0]
        # Only the compiler's unnamed literals, never exported objects.
        data = bytes.fromhex(''.join(re.findall(r'\$([0-9A-F]{2})',match[2])))
        if 0 in data[:-1]:
            return match[0]
        if data in pool:
            symbol = pool[data]
            return f'.import {symbol}\n{match[1]} = {symbol}\n'
        symbol = 'sharedString'+str(len(pool))
        pool[data] = symbol
        return f'.export {symbol}\n{symbol}:\n'+match[0]
    sections = re.split(r'(?m)(^\.segment\s+"[^"]+".*\n)',text)
    for i in range(1,len(sections),2):
        if '"RODATA"' in sections[i]:
            sections[i+1] = literal.sub(replace,sections[i+1])
    return ''.join(sections)
