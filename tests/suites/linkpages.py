"""Split only at phase boundaries. Keep the error handler and the shared
symbol table in resident memory. Each page is called from resident code."""
from pathlib import Path
import re
from compact import edit

def split_linkers(work):
    x=work/'x80'
    # Wide commands cannot use the classic $7100 staging tables.
    # BUCKET is at $a00, relocations at $c00, names at $e00.
    edit(x/'ld.c','#include "obj.h"','''#include "obj.h"
#undef names65
#define names65 ((Name65*)0xe00)
static u8 sym_frames[240],unit_frames[240];
#define PHASE(n) __attribute__((noinline,section(".ov" #n)))
''')
    edit(x/'sympage.h','(u8*)0x7300','sym_frames')
    edit(x/'ldunits.h','(u8*)0x7400','unit_frames')
    for fn in ['includeUnit','input','indexed','relocateUnit']:
        phase=3 if fn=='relocateUnit' else 1
        edit(x/'ld.c','static void '+fn+'(',f'static PHASE({phase}) void '+fn+'(')
    edit(x/'ldmodel.inc','static void choose(', 'static PHASE(2) void choose(')
    for n in ('ld','ld32'):
        path=x/('ld.c' if n=='ld' else 'ld32.inc')
        src=path.read_text()
        start=src.index('int program(int argc,char **argv){')
        code=src[start:src.rindex('}')].split('{',1)[1]
        if n=='ld':
            declarations,code=code.split('begin65();',1)
            declarations=re.sub(r'^    (u16 |u8 |char |Exec )',r'static \1',declarations,flags=re.M)
            setup,code=code.split('beginUnits();',1)
            options,code=code.split('    if(!nu||',1)
            policy,code=code.split('    outputIno=os->save',1)
            policy='    if(!nu||'+policy.replace('return 0;', 'return 1;')
            finish='    outputIno=os->save'+code
            # Keep large, rarely used output modes in a separate page.
            write,finish=finish.split('    for(i=0;i<nu;i++)relocateUnit',1)
            write=write.replace('goto alternate;', 'return 1;')
            finish='    if(!writeHeader()){\n    for(i=0;i<nu;i++)relocateUnit'+finish.replace('alternate:', '    }')
            parts=f'''static __attribute__((noinline)) int prepare(int argc,char **argv){{
{policy}
    return 0;
}}
static PHASE(3) int writeHeader(void){{
{write}
    return 0;
}}
static PHASE(3) int finish(void){{
{finish}
}}
'''
            calls='''    load_phase(1);
'''+options+'''
    if(prepare(argc,argv))return 0;
    load_phase(3);
    return finish();'''
        else:
            declarations,code=code.split('dest="a.out";',1)
            declarations=declarations.replace('    u16 i,j','static u16 i,j').replace('    Exec h;', 'static Exec h;')
            setup,code=code.split('beginUnits();',1)
            setup=setup.replace('begin65();','')
            options,code=code.split('    if(!nu||',1)
            prepare,finish=code.split('    logicalBlock=',1)
            parts='static PHASE(2) void prepare(void){\n    if(!nu||'+prepare+'}\nstatic PHASE(3) int finish(void){\n    logicalBlock='+finish+'}\n'
            calls='    dest="a.out";\n    load_phase(1);\n'+options+'    load_phase(2);prepare();\n    load_phase(3);return finish();'
        new=declarations+'''
static u16 pageIno;
static void load_phase(u8 id){
    if(!pageIno)pageIno=vol->find("/bin/'''+n+'''.ov");
    if(!pageIno)die("missing linker overlay");
    fetch(pageIno,(u16)(id-1)*PAGE_SIZE,(void*)(0xc000-PAGE_SIZE),PAGE_SIZE);
}
'''+parts+'''
int program(int argc,char **argv){
    begin65();
'''+setup+'    beginUnits();\n'+calls+'\n}'
        new=re.sub(r"\boverlay\b","overlayMode",new) if n=="ld" else re.sub(r"\bsuper\b","superIno",new)
        new=new.replace("choose(&h);","load_phase(2); choose(&h);")
        path.write_text(src[:start]+new+src[src.rindex('}')+1:])
