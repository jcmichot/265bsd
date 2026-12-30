"""Pack the V7 LR tables into read-only data for the installed X80 passes.

Never change the disk table used by the bootstrap. Expand and compare
every packed transition at build time, including parser error entries.
"""
from pathlib import Path
import re
import struct

target = Path("out/cross/pcc65/grammar.h")
grammar = target.read_text()
words = struct.unpack("<4864h", Path("pcc65/pcc.tbl").read_bytes())


def original(name):
    body = grammar.split(name+"[]={")[1].split("}")[0]
    return [int(x) for x in re.findall(r"-?\d+", body)]


def action(base, token):
    i = base + token
    if base and 0 <= i < 1979 and words[1979+i] == token:
        return words[i]
    return -1


def row(base):
    return frozenset((i, action(base, i)) for i in range(64) if action(base, i) >= 0)


def array(name, kind, values):
    suffix = "u" if kind == "u16" else ""
    rows = [",".join(str(n)+suffix for n in values[i:i+12])
            for i in range(0,len(values),12)]
    return "static const "+kind+" "+name+"[]={\n"+",\n".join(rows)+"\n};\n"


rules = original("yydefred")
assert len(rules) == 305
shift = list(dict.fromkeys([0, *words[4096:4706:2]]))
reduce = list(dict.fromkeys([0, *words[4097:4706:2]]))
assert len(shift) < 128 and len(reduce) < 256
# A negative match either terminates or jumps to a strictly smaller row.
# Common expression prefixes then occur only once for many parser states.
items = [row(b) for b in shift]
data = [128]
shifts = [0]
for entries in items[1:]:
    shared = max((i for i, sub in enumerate(items) if sub < entries),
                 key=lambda i: len(items[i]))
    shifts.append(len(data))
    for token, state in sorted(entries - items[shared]):
        assert 0 <= state < 512
        data.extend([token | (state >> 8)*64, state & 255])
    data.append(128 + shared)

# Most reduce rows use one production for a set of lookaheads.
masks = []
reductions = [0]
for base in reduce[1:]:
    pairs = row(base)
    choices = {result for token, result in pairs}
    if len(choices) == 1:
        mask = sum(1 << token for token, result in pairs)
        if mask not in masks:
            masks.append(mask)
        rule = choices.pop()
        assert 0 < rule < 256 and len(masks) <= 128
        reductions.append(0x8000 | masks.index(mask)*256 | rule)
    else:
        reductions.append(len(data))
        for token, rule in sorted(pairs):
            assert 0 < rule < 256
            data.extend([token, rule])
        data.append(128)


def decode(index, token):
    if index & 0x8000:
        return index & 255 if masks[(index >> 8) & 127] & (1 << token) else -1
    while index:
        key = data[index]
        if key >= 128:
            index = shifts[key-128]
        elif key & 63 == token:
            return data[index+1] + (key & 64)*4
        else:
            index += 2
    return -1


for bases, packed in [(shift, shifts), (reduce, reductions)]:
    for base, code in zip(bases, packed):
        for token in range(64):
            assert decode(code, token) == action(base, token)

pair = []
for state, rule in enumerate(rules):
    if rule:
        pair.append(255 + rule*256)
    else:
        pair.append(shift.index(words[4096+2*state]) +
                    256*reduce.index(words[4097+2*state]))

# State numbers are nine bits, so nonterminal gotos have a separate list.
# Element zero is the empty row. Bit 15 marks the last key of each list.
start, keys, values = [], [0], [0]
for base in original("yygindex"):
    start.append(len(keys) if base else 0)
    if base:
        for state in range(len(rules)):
            target_state = action(base, state)
            if target_state >= 0:
                keys.append(state)
                values.append(target_state)
        assert len(keys) > start[-1]
        keys[-1] |= 0x8000
    for state in range(len(rules)):
        i = start[-1]
        while i and (keys[i] & 32767) != state:
            i = 0 if keys[i] & 32768 else i+1
        assert (values[i] if i else -1) == action(base, state)
assert len(keys) < 256

packed = ("#define FASTLR 1\n" + array("lrPair","u16",pair) +
          array("lrShift","u16",shifts) + array("lrReduce","u16",reductions) +
          array("lrData","u8",data) +
          array("lrMask","u8",list(b"".join(x.to_bytes(8,"little") for x in masks))) +
          array("lrStart","u8",start) + array("lrKeys","u16",keys) +
          array("lrValues","u16",values))
grammar = re.sub(r"static const u8 yydefred\[\]=\{[^}]*\};", "", grammar)
grammar = re.sub(r"static const int yygindex\[\]=\{[^}]*\};", "", grammar)
target.write_text(grammar + packed)
