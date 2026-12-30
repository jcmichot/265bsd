"""Audit the guest include path and the K&R definitions on the V7 disk."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from installbin import Volume

volume = Volume(Path('265bsd-02739.po').read_bytes())

def read(path):
    inode = 2
    for name in path.split('/'):
        inode = volume.entries(inode)[name]
    return volume.bytes(inode)

# Extract the exact files used by BSD65, without the host's system headers.
with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    for folder, files in {
        'pcc': 'front.c back.c tree.h target.h native.h pages.h large.h grammar.h flow.c init.c initmain.c',
        'x80': 'cc.c macros162.h pcc.c pcc1.c pcc16.c pccg16.c pccpack.c pcc2.c pccw.c pccx.c',
        '': 'aout.h'
    }.items():
        for name in files.split():
            path = Path(folder) / name
            target = root / path
            target.parent.mkdir(exist_ok=True)
            data = read('usr/src/' + str(path))
            local = {'pcc':'pcc65', 'x80':'x80', '':'kernel-src'}[folder]
            if data != (Path(local) / name).read_bytes():
                raise ValueError('Different source on disk: ' + str(path))
            target.write_bytes(data)
    headers = root / 'include'
    headers.mkdir()
    for name in ('ctype.h', 'setjmp.h', 'stdlib.h', 'string.h'):
        (headers / name).write_bytes(read('usr/include/' + name))

    for path in sorted(root.glob('*/*.c')):
        if path.name in ('front.c', 'back.c', 'cc.c'):
            continue  # included by the corresponding single-pass driver
        cmd = [os.environ.get('CC','cc'), '-std=gnu89', '-nostdinc',
               '-Iinclude', '-D__PCC65__', str(path)]
        source = subprocess.check_output(cmd + ['-E', '-P'], cwd=root, text=True)
        if re.search(r'\b(const|void|volatile|__fastcall__|inline)\b', source):
            raise ValueError('Host type in ' + path.name)
        for args in re.findall(r'^[\w *]+\(([^()\n]*)\)\n(?:[\w *]+;\n)*\{', source, re.M):
            if args and not re.fullmatch(r'\w+(?:,\s*\w+)*', args):
                raise ValueError('Typed definition in ' + path.name + ': ' + args)
        # Syntax only. Host pointers and calling conventions differ.
        subprocess.run(cmd + ['-fsyntax-only', '-w'], cwd=root, check=True)
        print(path.name, 'OK')
