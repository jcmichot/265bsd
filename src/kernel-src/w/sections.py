"""Conserver le placement des overlays cc65 dans les objets ELF MOS."""
import re,sys
kinds={'code':'text','rodata':'rodata','data':'data','bss':'bss'}
current={k:k.upper() for k in kinds}
stack={k:[] for k in kinds}
for line in sys.stdin:
    m=re.match(r'#pragma\s+(\w+)-name\s*\(([^)]*)\)',line)
    if not m:
        print(line,end='')
        continue
    kind,arg=m.groups()
    if arg.strip()=='pop':
        current[kind]=stack[kind].pop()
    else:
        if 'push' in arg:
            stack[kind].append(current[kind])
        current[kind]=arg.split('"')[1]
    section=kinds[kind]
    print(f'#pragma clang section {section}=".{section}.{current[kind]}"')
