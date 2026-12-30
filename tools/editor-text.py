"""Generate the plain 80-column version of the editor guide for V7."""
import re, textwrap, unicodedata
from pathlib import Path
src=Path('docs/editor.md').read_text()
src=re.sub(r'<a id=.*?</a>', '', src)
src=re.sub(r'\[([^]]+)\]\(#[^)]+\)',r'\1',src)
src=src.replace('’',"'").replace('œ','oe').replace('—','-').replace('**','').replace(chr(96),'')
rows=[]
for line in unicodedata.normalize('NFKD',src).encode('ascii','ignore').decode().splitlines():
    if line.startswith('|---'):continue
    rows.extend(textwrap.wrap(line.strip('| '),78,break_on_hyphens=False) or [''])
Path('docs/ascii/EDITOR.TXT').write_text('\n'.join(rows)+'\n')
