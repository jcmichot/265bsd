"""Generate tiny-configuration key bindings and compile selected upstream code.
Source: GNU nano 1.0.9. The original, unpatched tarball is shipped alongside.
"""
import re,tarfile,hashlib
from pathlib import Path
src=Path('nano-1.0.9')
archive=Path('nano-1.0.9.tar.gz')
assert hashlib.sha256(archive.read_bytes()).hexdigest()=='e4cd864e44b1efe24f0260fd491fabeed190bdb04e0713ae6298d220cdf034fb'
if not src.exists():
    with tarfile.open(archive) as tf:tf.extractall(filter='data')
def read(unit):
    return (src/unit).read_text('latin1')
def function(unit,name):
    text=read(unit+'.c')
    first=text.index('int '+name+'(')
    last=text.index('\n}',first)+2
    body=text[first:last]
    body=re.sub(r"Save modified buffer .*?\? ", "Save edits? y/n ", body)
    # The paged view uses logical absolute coordinates in place of list
    # pointers. Keep the upstream transitions between adjacent lines.
    body=body.replace('strlen(current->data)','end-start')
    body=body.replace('current != fileage','start != 0')
    body=body.replace('strlen(current->prev->data)','previous_width()')
    return 'static '+body+'\n'
config=read('configure.in').split('--enable-tiny')[1].split('fi])')[0]
defs=re.findall(r'AC_DEFINE\((\w+)\)',config)
assert 'NANO_SMALL' in defs
header=read('nano.h')
keys=dict(re.findall(r'^#define\s+(NANO_\w+)\s+(\w+)',header,re.M))
bind=read('global.c')
commands=re.findall(r'sc_init_one\(&main_list\[\d+\],\s*(NANO_\w+_KEY),[^;]*?,\s*(\w+)\);',bind)
out=['/* Derived from GNU nano 1.0.9, Chris Allegretta, GPL-2.0-or-later. */']
out.extend('#define '+d+' 1' for d in defs)
for unit,names in [('move','do_home do_end do_right do_left'),('nano','do_tab do_enter_void do_exit'),('files','do_writeout_void'),('search','do_gotoline_void')]:
    out.extend(function(unit,n) for n in names.split())
Path('upstream.inc').write_text('\n'.join(out))
seen=set()
with open('keys.inc','w') as f:
    for key,fn in commands:
        if fn in ('do_justify','do_spell','do_help','do_unjustify') or key in seen:continue
        if key in ('NANO_JUSTIFY_KEY','NANO_UNJUSTIFY_KEY'):continue
        value=keys[key]
        while value in keys:value=keys[value]
        seen.add(key)
        f.write(f'case {value}: {fn}(); break; /* {key} */\n')
