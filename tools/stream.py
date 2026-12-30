"""Link mutually exclusive TCP and application code at the same address."""
from pathlib import Path
import re
import subprocess
from aout import image

def build(programs):
    source = Path('tmp5/sessions.c').read_text()
    shared = Path('x80/sessions.inc').read_text()
    source = source[:source.index('static u8 parse(')]
    source = source.replace('u8 frame[1520];',
        '#pragma bss-name(push,"FRAME")\nu8 frame[1520];\n#pragma bss-name(pop)')
    source = source.replace('put(payload+14,1024)', 'put(payload+14,512)')
    source += shared[shared.index('static u8 incoming'):shared.index('static u8 acceptone')]
    Path('tmp5/packet.c').write_text('#pragma code-name("PACKET")\n'+source+'#include "packet.inc"\n')

    subprocess.run(["cl65","-Os","-t","none","--cpu","65c02","-D","BSD65_SOURCE_TREE",
        "-I","x80","-C","x80/x20.cfg","-o","tmp5/wrsync.raw","x80/start.s",
        "rsync/fast.s","rsync/rsync.c","x80/lib.c"],check=True)
    programs["/lib/wrsync"]=image(Path("tmp5/wrsync.raw").read_bytes(),4,entry=0x7000)
    rs = Path('rsync/rsync.c').read_text()
    rs = rs[:rs.index('static void wr(')] + '#include "rsnet.inc"\n' + rs[rs.index('static u8 rawbyte'):]
    rs = rs[:rs.index('    if(!*mon->slot)')] + rs[rs.index('    if(base){',rs.index('mon=os->monitor;')):]
    rs = rs[:rs.index('offline:')] + rs[rs.index('usage:',rs.index('offline:')):]
    link(programs,'csrsync','rtcp',rs,['rsync/fast.s'])
    link(programs,'csftp','ftcp',ftp_source(),['-D','FTP_CLIENT','-D','RAW_ARGS'])

def link(programs,name,layer,source,extra):
    path=Path('tmp5',name+'.c')
    path.write_text('#pragma code-name("CLIENT")\n'+source)
    layout=path.with_suffix('.map')
    raw=path.with_suffix('.raw')
    subprocess.run(['cl65','-Os','-t','none','--cpu','65c02','-D','BSD65_SOURCE_TREE',
        '-D','ROUTE_TABLE','-I','x80','-I','rsync','-I','tmp5','-C','x80/stream.cfg',
        '-m',layout,*extra,'-o',raw,'x80/start.s',path,'tmp5/packet.c','x80/gate.c',
        'tmp5/crystal.s','x80/nexthop.s','x80/lib.c'],check=True)
    sections={r.split()[0]:int(r.split()[2],16) for r in layout.read_text().splitlines()
              if r.startswith(('CLIENT ','FRAME ','BSS '))}
    print(name,sections,flush=True)
    assert sections['CLIENT']>=sections['FRAME'] and sections['BSS']<0xc000
    programs['/lib/'+name]=image(raw.read_bytes(),4,entry=0x7000)
    programs['/lib/'+layer]=Path('tmp5/packet.bin').read_bytes()

def ftp_source():
    app=Path('kernel-src/ftp.c').read_text()
    line=Path('kernel-src/client.inc').read_text()
    app=('#include "ftpnet.inc"\n'+line[line.index('static u8 netline'):]+
         app[app.index('#define SHOW'):])
    app=re.sub(r'^#pragma.*|^#define (FILES|usedNames|overflow) .*','',app,flags=re.M)
    app=app.replace('off=avail=0;','').replace('decimal(','number4(')
    app=app.replace('!slot||serial==3||!init()', '!*os->cs').replace('W5100','Ethernet')
    app=app[:app.index('        xid=')]+'''        puts80("Use an IPv4 address with open");return 0;
    }
    '''+app[app.index('if(connectto(CTRL'):]
    app=app.replace("if(!dial(arg,b))", "if(needResolver(arg,b))return 2;\n        if(!dial(arg,b))")
    app=app.replace('rd(DATA+3)==28&&!stable(DATA+38)','streams[DATA].fin')
    app=app.replace('!openport(DATA,port,1)||!op(DATA,2)','!operate(LISTEN4,DATA,0,port)')
    app=app[:app.index('static u8 acceptPeer')]+'''static u8 acceptPeer(void){
        return operate(ACCEPT4,DATA,0,0);
    }
    '''+app[app.index('static u8 restart'):]
    app=app.replace("if(!*local||strlen(local)>14||strchr(local,'/'))return 0;", """{
            char *leaf=strrchr(local,'/');
            leaf=leaf?leaf+1:local;
            if(!*leaf||strlen(leaf)>14)return 0;
        }""")
    app=app.replace('if(ino){text("FILE EXISTS', 'if(!strcmp(local,"/dev/null"))ino=32769u;else if(ino){text("FILE EXISTS')
    app=app.replace("ino=fs->create(local,0);","if(!ino)ino=fs->create(local,0);")
    app=app.replace("if(n&&fs->write","if(n&&ino!=32769u&&fs->write")
    app=app.replace("if(!ok&&kind==GET","if(!ok&&ino!=32769u&&kind==GET")
    app=app.replace('chdir65(arg)'  ,'localDir(arg)')
    app=app.replace("char *host,*p,*user", 'char *service="",*host,*p,*user')
    app=app.replace('if(!strcmp(word,"-i"))', 'if(!strcmp(word,"--port")){service=arg;arg=split(arg);}else if(!strcmp(word,"-i"))')
    app=app.replace('dial(host,"")','dial(host,service)')
    app=app.replace('void ftpcmd' ,'static void ftpMain')
    return app+'''
int program(int argc,char **argv){
    serialPort=os->monitor->m->launches+REG(0x4e)*37u;
    ftpMain("ftp",os->arguments);
    if(*reopen){
        strcpy(os->consoleLine,reopen);
        os->arguments=os->consoleLine;
        os->command="/lib/csinet";
        os->monitor->m->refresh=7;
    }
    return failed;
}
'''
