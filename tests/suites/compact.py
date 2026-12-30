"""X80-only changes, applied to disposable compiler sources."""
from pathlib import Path

def edit(path, old, new):
    text=path.read_text()
    assert old in text, (path,old)
    path.write_text(text.replace(old,new))

def adapt(work):
    edit(work/"x80/as.c","*(u8*)0x7500","*(u8*)0x0fff")
    edit(work/"x80/as.c","extern char word[48];","char word[48];")
    edit(work/"x80/as.c","#define textBlock ((u8*)0x7100)","u8 textBlock[512], sym_frames[147], reloc_frames[129];")
    edit(work/"x80/as.c","(u8*)0x7300","sym_frames")
    edit(work/"x80/as.c","(u8*)0x7400","reloc_frames")
    # The C4 diagnostic contains only a 16-bit source line.
    edit(work/'x80/cc1.c','dec80(lineno,1)','os->decimal(lineno)')
    # The no-pipeline Pascal passes can borrow the same foreground scratch
    # window as PCC. Never put this in the common ABI or the command drivers.
    scan=work/'ports/pascal/scan.h'
    edit(scan,'static PassInput input;\nstatic PassOutput dest;',"""
#ifdef STREAM_SCRATCH
_Static_assert(sizeof(PassInput)+sizeof(PassOutput)<=1536,"stream window");
#define input (*(PassInput *)0xa00)
#define dest (*(PassOutput *)(0xa00+sizeof(PassInput)))
#else
static PassInput input;
static PassOutput dest;
#endif""")
    # Use the actual width of the decimal conversion requested by cc65.
    for folder in ['x80','ansi/x80']:
        edit(work/folder/'lib.h','#define utoa ultoa','char *utoa(unsigned,char*,int);')

# Wrappers are resident. On nested calls restore the caller's page before
# returning to the in-window return address, even for mutual recursion.
groups={
    'pasgen':[['for_loop'],['reference'],['call_sub'],['write_call','simple']],
    'pasxtype':[['readshape'],['dimension','boundval'],['declarations','namedtype'],['body','item']],
}
def pages(work):
    import re
    pas=work/'ports/pascal'
    (pas/'overlay.h').write_text(Path('suites/overlay.h').read_text())
    for name,groupset in groups.items():
        filename='pastype' if name=='pasxtype' else name
        src=(pas/(filename+'.c')).read_text()
        if name=='pasxtype':
            src='#define EXTRA\n'+src
            src=src.replace('#include "scan.h"',(pas/'scan.h').read_text())
        anchor='static int put_text' if name=='pasgen' else 'static void next('
        pre='#define OVERLAY_PATH "/lib/'+name+'.ov"\n#include "overlay.h"\n'
        src=src.replace(anchor,pre+anchor,1)
        for i,group in enumerate(groupset,1):
            for fn in group:
                pat=r'static (void|int|Shape \*|Binding \*)\s*'+fn+r'\(([^)]*)\)\s*\{'
                m=re.search(pat,src)
                assert m,fn
                ret,args=m.groups()
                vals='' if args=='void' else ','.join(a.strip().split()[-1].strip('*') for a in args.split(','))
                out='' if ret=='void' else ret+' result='
                done='' if ret=='void' else 'return result;'
                wrapper=f"""static {ret} overlay_{fn}({args});
static __attribute__((noinline)) {ret} {fn}({args}){{
    u8 previous=current_page;
    select_page({i});
    {out}overlay_{fn}({vals});
    select_page(previous);
    {done}
}}
static __attribute__((noinline,section(".ov{i}"))) {ret} overlay_{fn}({args}){{"""
                src=src[:m.start()]+wrapper+src[m.end():]
        src=src.replace('#include "entry.h"','#define program run_overlay\n#include "entry.h"\n#undef program\nint program(int argc,char **argv){if(setjmp(overlay_error)){puts80("overlay read");return 2;}return run_overlay(argc,argv);}')
        (pas/(name+'.c')).write_text(src)
