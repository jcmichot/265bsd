# Keep the local path of find and du intact. Remote entries carry names,
# not durable inode numbers: resolve each child just before visiting it.
for name,source in (('find','tmp3/find.c'), ('du','x80/du.c')):
    code=read(source).replace('#include "lib.h"','#include "lib.h"\n#include "direntry.inc"')
    if name=='find':
        code=code.replace('    struct {u16 ino;char name[15];}', '    static struct {u16 ino;char name[15];}')
        code=code.replace('Pathname[200]','Pathname[256]').replace('char name[15];} ent;', 'char name[267];} ent;')
        code=code.replace('n=directoryEntry(f->ino,f->offset,&ent);','''if (networkDir(f->ino)) {
                if (!nextName(f->ino,&f->offset,ent.name)) {
                    if(f->offset<vol->size(f->ino))warning("directory read error");
                    depth--;
                    continue;
                }
                ent.ino=1;
            } else {
            n=directoryEntry(f->ino,f->offset,&ent);''').replace('f->offset+=16;ent.name[14]=0;', 'f->offset+=16;ent.name[14]=0;\n            }')
        code=code.replace('current=CHILDINO(f->ino,ent.ino);','current=networkDir(f->ino)?vol->find(Pathname):CHILDINO(f->ino,ent.ino);')
    else:
        code=code.replace('name[DIRSIZ+1]', 'name[267]')
        code=code.replace('if(vol->read(ino,offset,&dentry,16)!=16)', '''if(networkDir(ino)){
            if(!nextName(ino,&offset,dentry.name)){
                if(offset<vol->size(ino))warning("directory read error");
                break;
            }
            if(offset==16){
                dirsize=vol->size(ino);
                blocks=(dirsize+BSIZE-1)>>BSHIFT;
            }
            offset-=16;
            dentry.ino=1;
        }else{
        if(vol->read(ino,offset,&dentry,16)!=16)''').replace('dentry.name[DIRSIZ]=0;', 'dentry.name[DIRSIZ]=0;\n        }')
        code=code.replace('descend(CHILDINO(ino,dentry.ino),','descend(networkDir(ino)?vol->find(path):CHILDINO(ino,dentry.ino),')
    raw=cc(name,code,'-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -I tmp3 -C x80/x20.cfg x80/start.s SOURCE lazy/extended.c')
    install(name,av(image(raw,4,entry=0x7000)))
