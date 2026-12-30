"""Exercise indexed help, diagnostics, syntax and native editing in one guest."""
from pathlib import Path
src = Path('tests/gnu-bench.py').read_text()
a = src.index('    for(const [cmd')
b = src.index("    await until('fsck'",a)
src = src[:a]+r"""
    keys.push(...Buffer.from('/bin/bash-2.05b -i\rhelp echo\rno_such_cmd\rif true; then echo OKIF; fi\rcho TEST\x01e\x05X\rexit\recho END\r'));
    await until('','END');
    console.log(screen());
    for(const s of ['echo: echo','command not found','\nOKIF\n','\nTESTX\n'])
        assert.ok(screen().includes(s),s);
"""+src[b:]
exec(src)
