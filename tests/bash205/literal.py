"""Exercise the shortcut, shadowing functions and expansion fallbacks."""
from pathlib import Path
src=Path('tests/gnu-bench.py').read_text()
a=src.index('    for(const [cmd')
b=src.index("    await until('fsck'",a)
src=src[:a]+r"""
    keys.push(...Buffer.from('/bin/bash-2.05b -i\recho PLAIN\rfalse\recho STATUS=$?\rv=VALUE\recho "$v test"\recho $(echo INNER)\recho() { printf "FUNC-%s\\n" "$1"; }\recho MASK\runset -f echo\recho AGAIN\rexit\recho END\r'));
    await until('','END');
    console.log(screen());
    for(const s of ['PLAIN','STATUS=1','VALUE test','INNER','FUNC-MASK','AGAIN'])
        assert.ok(screen().includes('\n'+s+'\n'),s);
"""+src[b:]
exec(src)
