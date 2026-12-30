"""Check erasure, GNU undo, cursor motion and fallback beyond column 79."""
from pathlib import Path
src=Path('tests/gnu-bench.py').read_text()
a=src.index('    for(const [cmd')
b=src.index("    await until('fsck'",a)
src=src[:a]+r"""
    keys.push(...Buffer.from('/bin/bash-2.05b -i\recho ABCD\x08X\recho 1234\x08\x1f\rcho TEST\x01e\x05X\recho '+ 'v'.repeat(68)+'\rexit\recho END\r'));
    await until('','END');
    console.log(screen());
    for(const expected of ['\nABCX\n','\n1234\n','\nTESTX\n','\n'+'v'.repeat(68)+'\n'])
        assert.ok(screen().includes(expected),expected);
"""+src[b:]
exec(src)
