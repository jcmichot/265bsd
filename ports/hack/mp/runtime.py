"""Bank selected cc65 library objects while keeping their public ABI."""
from pathlib import Path
import re
import struct
import subprocess

# Only regular subroutines may be gated. In particular setjmp, longjmp,
# hardware-stack helpers and routines with inline operands stay resident.
# Arithmetic and formatting are frequent even inside the map scan.
# Place their original object code in the process bank without wrappers.
fast = {2,3,5}
groups = [
    'strftime gmtime',
    'mktime strtol atoi ludiv lmul',
    '_printf vsnprintf vsprintf vfprintf ltoa',
    # Keep allocation, integer arithmetic and common Readline string
    # operations in one window. Avoid evicting malloc on every keystroke.
    'malloc realloc free udiv mul toslong mul8 memmove strncpy strncmp time fputc fputs fwrite fmisc strrchr',
    'strtoul puts strnicmp',
    'locale stricmp fdopen localtime printf strpbrk strcat sprintf fprintf strlower fclose',
    'fgets fgetc _fopen',
]

def move_object(path, segment):
    """Edit only complete string-pool entries, preserving all offsets."""
    obj=bytearray(path.read_bytes())
    if struct.unpack_from('<IH',obj)!=(0x616e7a55,17):
        raise ValueError('This pass requires cc65 object format 17')
    start,size=struct.unpack_from('<II',obj,64)
    exports=subprocess.check_output(['od65','--dump-exports',path],text=True)
    names=re.findall(r'Name:\s+"(\w+)"',exports)
    # vsprintf jumps to vsnprintf after pushing AX itself. Keep this
    # private entry in the same window and do not insert a gate.
    if path.name=='vsnprintf.o':names.remove('vsnprintf')
    if not names:
        raise ValueError(path)
    if segment=='FAST':names=[]
    replacements={'CODE':segment}
    for name in names:
        replacements[name]='Z'+name[1:]
    def number():
        nonlocal start
        value=shift=0
        while True:
            b=obj[start]
            start+=1
            value|=(b&127)<<shift
            if b<128:return value
            shift+=7
    end=start+size
    for _ in range(number()):
        n=number()
        key=obj[start:start+n].decode('latin1')
        if key in replacements:
            new=replacements.pop(key).encode()
            if len(new)!=n:raise ValueError(key)
            obj[start:start+n]=new
        start+=n
    if start!=end or replacements:raise ValueError(path)
    path.write_bytes(obj)
    return names

def bank_runtime(folder, first, selected=groups):
    lib=Path(subprocess.check_output(['cl65','--print-target-path'],text=True).strip()).parent/'lib/none.lib'
    # Exclude original definitions during archive resolution.
    if selected is groups:
        import shutil
        shutil.copyfile(lib,folder/"resident.lib")
        subprocess.run(["ar65","d","resident.lib",*(n+".o" for g in groups for n in g.split())],cwd=folder,check=True)
    objects=[]
    assembly=['.segment "CODE"']
    page=first
    for i,group in enumerate(selected):
        segment='FAST' if i in fast else f'R{page:03d}'
        if i not in fast:page+=1
        names=[name+'.o' for name in group.split()]
        subprocess.run(['ar65','x',lib,*names],cwd=folder,check=True)
        for obj in names:
            path=folder/obj
            if obj == "mul8.o":
                # Keep the original export names and zero-page ABI.
                output = "runtime_mul8.o"
                subprocess.run(["ca65", "--cpu", "65c02", "-o", output,
                                Path(__file__).with_name("mul8.s").resolve()],
                               cwd=folder, check=True)
                objects.append(output)
                continue
            for symbol in move_object(path,segment):
                assembly.extend([f'.export {symbol}',f'{symbol}: jsr mp_call',
                                 f'.word {page-1},Z{symbol[1:]}','rts'])
            output='runtime_'+obj
            path.replace(folder/output)
            objects.append(output)
    return objects,assembly

def gate_archive(folder, wrappers):
    """Use archive selection to leave unused ABI entry points out of RAM."""
    archive=folder/'gates.lib'
    archive.unlink(missing_ok=True)
    members=[]
    for i in range(1,len(wrappers),4):
        source=folder/f'gate{i}.s'
        obj=source.with_suffix('.o')
        source.write_text('.autoimport on\n.segment "CODE"\n'+'\n'.join(wrappers[i:i+4])+'\n')
        subprocess.run(['ca65','--cpu','65c02',source,'-o',obj],check=True)
        members.append(obj)
    subprocess.run(['ar65','a',archive,*members],check=True)
    return archive
