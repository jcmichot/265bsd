"""Use the same boot harness on a non-aligned file and two short records."""
from pathlib import Path
src=Path('tests/llvm12/bench.py').read_text()
a=src.index('k=int(')
b=src.index('for name,data')
src=src[:a]+"""lines=bytes(range(256))*2+b'!'
fixtures={'rows':lines,'words':b'alpha one\\nbeta two\\n'}
"""+src[b:]
a=src.index('commands=')
b=src.index('for cmd in commands:')
src=src[:a]+"""commands=['dd if=rows of=dup bs=512','cmp rows dup','sed s/alpha/gamma/g words',
    'awk END{print NF} words','awk {print NR} words','echo $$','echo $?']
"""+src[b:]
src=src.replace('for cmd in commands:\n    n=', 'for cmd in commands:\n    if cmd.startswith("echo"):continue\n    n=')
# Reduce host-only copies for this small validation bench.
src=src.replace("    subprocess.run(['node'", "    del v\n    subprocess.run(['node'")
src=src.replace("src=Path('tests/test-apple2js.cjs').read_text()", """src=Path('tests/test-apple2js.cjs').read_text()
src=src.replace("Uint8Array.from(fs.readFileSync(process.env.IMAGE||'out/bsd65.po'))","fs.readFileSync(process.env.IMAGE);fs.unlinkSync('disk.po')")
src=src.replace("const initial=Buffer.from(bytes);","const initial=bytes;")
src=src.replace("const source = fs.readFileSync(path, 'utf8');",
     "const source = fs.readFileSync(path, 'utf8').replace('new Uint8Array(rawData.slice(offset, offset + 0x200))','new Uint8Array(rawData, offset, 512)');")""")
src=src.replace("fs.writeFileSync('after.po',Buffer.from((await sp.getBinary(1)).data));",
    "for(let i=0;i<blocks;i++)bytes.set(await sp.disks[1].read(i),512*i); fs.writeFileSync('disk.po',bytes);")
src=src.replace("result=Volume(bytearray((p/'after.po').read_bytes()))","result=Volume((p/'disk.po').read_bytes())")
exec(src)
