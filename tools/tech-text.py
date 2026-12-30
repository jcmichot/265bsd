"""Render TECH.md for the Apple 80-column console, with a line index."""
import html
import re
import textwrap
from pathlib import Path

WIDTH = 78
source = Path('docs/TECH.md')
output = Path('docs/ascii/TECH.TXT')
punctuation = str.maketrans({'“':'"', '”':'"', '’':"'", '–':'-', '—':'-', '·':'/'})
rows = []
sections = []
code = False

def plain(text):
    """Keep punctuation in literals and remove Markdown escapes in prose."""
    parts = text.split(chr(96))
    for i in range(0, len(parts), 2):
        part = re.sub(r'\[([^]]+)\]\([^)]+\)', r'\1', parts[i])
        parts[i] = html.unescape(re.sub(r'\\([^a-zA-Z0-9\s])', r'\1', part.replace('**', '')))
    return ''.join(parts)

# Keep the language reference available on the disk in the same indexed guide.
manual = source.read_text(encoding="utf-8")
languages = source.with_name("LANGUAGES.md").read_text(encoding="utf-8")
marker = "## Utilities and interactive programs"
assert manual.count(marker) == 1
languages = re.sub(r'^#(?=#* )', '##', languages, flags=re.M)
manual = manual.replace(marker, languages + "\n" + marker)
for raw in manual.translate(punctuation).splitlines():
    if raw.startswith(chr(96)*3):
        code = not code
        continue
    line = raw if code else plain(raw)
    if not code and line.startswith('|'):
        if re.fullmatch(r'[|: -]+', line):
            continue
        line = ' | '.join(cell.strip() for cell in line.strip('|').split('|'))
    title = None if code else re.match(r'^(#+) (.*)', line)
    if title:
        depth, label = title.groups()
        if len(depth) > 1:
            sections.append((len(rows), '  '*(len(depth)-2) + label))
        rows.extend([label.upper() if len(depth) <= 2 else label,
                     ('=' if len(depth) <= 2 else '-') * WIDTH])
    else:
        rows.extend(textwrap.wrap(line, WIDTH, break_on_hyphens=False,
                                  subsequent_indent='  ' if raw.startswith('|') else '') or [''])

# Insert the index just before the first chapter. Line numbers start at one.
index = ['CONTENTS' + 'LINE'.rjust(44), '-' * WIDTH]
for pos, label in sections:
    number = pos + len(sections) + 4
    index.append(label.ljust(46, '.') + str(number).rjust(6))
index.append('')
rows[sections[0][0]:sections[0][0]] = index
assert not code and all(len(row) <= WIDTH for row in rows)
output.write_bytes(('\n'.join(rows)+'\n').encode('ascii'))
