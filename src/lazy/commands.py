# Rebuild the readers sharing the BRK argument and file adapters.
for header in ('io.h','argv.h','longargs.h'):
    code=read('bin-src/'+header)
    code=code.replace('strlen(file)>47','strlen(file)>(writing?47:127)')
    code=code.replace('strcpy(PATH,file);FD=writing;fd=openfd();','''if (strlen(file)>47) { strcpy(BUF,file); FD=4; }
    else { strcpy(PATH,file); FD=writing; }
    fd=openfd();''')
    if header=='io.h':
        code=code.replace('static void error(const char *s) {puts65(s);flush();leave(2);}',read(out/'diagnostic.inc'))
        code=code.replace('if(fd==255)error(writing?"WRITE ERROR":"NO FILE");',
            'if(fd==255){emitError(file);error(writing?": cannot open for writing":": cannot open for reading");}')
    (out/header).write_text(code)
exec(read(out/'expand.py'))
for unit,commands in [('v7-echo','echo'),('v7-cat','cat'),('v7-wc','wc'),('v7-sum','sum'),
        ('v7-compare','cmp comm'),('v7-findline','look'),('more','more'),
        ('v7-uniq','uniq'),('v7-checkeq','checkeq'),('lines','head'),('system','cp')]:
    for name in commands.split():
        code=read('bin-src/'+unit+'.c').replace('strlen(args)>47','strlen(args)>127')
        code=code.replace('strcpy(PATH,args);FD=0;in=openfd();','''if (strlen(args)>47) { strcpy(BUF,args); FD=4; }
    else { strcpy(PATH,args); FD=0; }
    in=openfd();''')
        if name=='cp':
            code=code[:code.index('#if defined(CMD_clear)')]+read(out/'copy.inc')
        flags='-D FLAT_ARGS ' if unit in ('lines','system') else ''
        raw=cc(name,code,'-Os -D LONG_ARGS -D CMD_'+name+' '+flags+
            '-I bin-src -C bin-src/user.cfg bin-src/start.s bin-src/dircall.s SOURCE')
        install(name,av(image(raw,1,out/(name+'.map'))))
raw=cc('size',read(out/'filesize.c'),'-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -C x80/x.cfg x80/start.s SOURCE lazy/extended.c')
install('size',av(image(raw,4,entry=0x8000)))
v.put(v.node(v.entries(10)['size']),0o101555)

# The X80 fast path is selected by the kernel for an unqualified cp.
source=read('v12/tools.c').replace('#include "proput.h"','#include "../v12/proput.h"')

source=source.replace('#include "copy.inc"',read(out/'pcopy.inc'))
source=source.replace('if(result)puts80("FILE ERROR");','')
flags='-Os -D RAW_ARGS -D CMD_cp -C x80/x.cfg x80/start.s SOURCE x80/lib.c'
install('pcopy',image(cc('pcopy',source,flags,0xac00),4),lib)
