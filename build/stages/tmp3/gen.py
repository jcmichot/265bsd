from pathlib import Path
import subprocess
for part in ['cap','driver']:
    subprocess.run(['cl65','-t','none','-o','tmp3/'+part,'tmp3/'+part+'.s'],check=True)
raw=Path('tmp3/driver').read_bytes()
assert len(raw)==95
Path('tmp3/driver.h').write_text('static const u8 driver[]={'+','.join(map(str,raw))+'};\nstatic const u8 hook[]={0xad,0x39,0x66,0x4c,0x00,0x10};\n')
def make(name,code):
    Path('tmp3/'+name).write_text(code)
# Keep the RAM mount name in memory. No mtab replay or disk binding.
src=Path('x80/multi.h').read_text().replace('if(!MROOT[slot]||!os->block','if(!MROOT[slot]||(MDRIVE[slot]!=127&&!os->block').replace('mountPage))return 0;\n    MSLOT','mountPage)))return 0;\n    MSLOT',1).replace('    memcpy(os->point,','    if(proDrive==127)strcpy(os->point,"/tmp");else memcpy(os->point,')
make('multi.h',src)
src=Path('x80/fstab.h').read_text().replace('    outs("AUX /ram','    if(route(127)<MCOUNT){outs("AUX /ram: ");dec80(used,1);putchar(47);dec80(pages,1);puts80(" pages");return;}\n    outs("AUX /ram')
src=src.replace('if(vol->find(pathName)!=12||!purge(12,0))puts80("tmpfs: cleanup incomplete");','if(vol->find(pathName)!=12||!purge(12,0))puts80("tmpfs: cleanup incomplete");\n            /* The boot script starts RAM V7 after cleanup. */')
make('fstab.h',src)
src=Path('v12/tools.c').read_text().replace('#include "multi.h"','#include "multi.h"\n#include "tmpfs.h"')
src=src.replace('    if(proDrive<64','    if(proDrive==127)return "tmpfs";\n    if(proDrive<64').replace('    puts80("tmpfs        tmpfs','    if(route(127)==MCOUNT)puts80("tmpfs        tmpfs')
src=src.replace('    if((*os->cwd>16384','    if(MDRIVE[mi]==127){puts80("tmpfs: busy");return 1;}\n    if((*os->cwd>16384')
make('tools.c',src)
