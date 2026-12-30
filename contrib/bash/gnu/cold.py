"""Pack NUL-terminated strings into the indexed MP1 file after yacc tables."""
import ast
import re
import sys
from pathlib import Path

output = Path(sys.argv[1])
data = bytearray(output.read_bytes())
index = {}
def handle(literal):
    value = ast.literal_eval(literal).encode('latin1') + b'\0'
    if value not in index:
        assert len(value) <= 256 and len(data) < 65536
        index[value] = len(data)//2
        data.extend(value)
        if len(data)%2:
            data.append(0)
    return '(char *)%du' % index[value]

table = Path('builtins/builtins.c')
text = table.read_text('latin1')
text = re.sub(r'"(?:[^"\\]|\\.)*"(?=, \(char \*\)NULL \})|"/usr/lib/b205/[^"]+"',
              lambda m: handle(m[0]), text)
table.write_text(text,'latin1')
for unit in Path(sys.argv[2]).read_text().split():
    f = Path(unit)
    text = original = f.read_text('latin1')
    text = re.sub(r'(shell_builtins\[i\]\.short_doc|current_builtin->short_doc)',r'cold_text(\1)',text)
    if unit == 'builtins/help.c':
        text = text.replace('doc[0]', 'cold_text(doc[0])').replace('doc && cold_text(doc[0])','doc && doc[0]')
    else:
        text = re.sub(r'((?:builtin_error|internal_error|report_error)\s*\(\s*)("[^"\\\n]{12,}")(?=\s*[,)])',
                      lambda m:m[1]+'cold_text('+handle(m[2])+')',text)
    if text != original:
        f.write_text('extern char *cold_text(const char *);\n'+text,'latin1')
output.write_bytes(data)
print('Cold strings',len(index),'table bytes',len(data))
