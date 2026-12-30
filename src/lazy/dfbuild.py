# Keep local disk, RAM filesystem and mount selection code unchanged.
source=read('tmp5/tools.c')
source=source.replace('static u8 h,inodes;', 'static u8 h,inodes;\n#include "dfspace.inc"')
# TMPFS sector I/O reuses the mount name scratch area.
source=source.replace('row(device,total,free,nodes,unused,path);',
                      'row(device,total,free,nodes,unused,drive==127?(const char*)"/tmp":path);')
# A 64-bit byte count has at most 17 decimal digits in 512-byte blocks.
source=source.replace('dec80(blocks,9)', 'dec80(blocks,18)')
source=source.replace('   Blocks     Used    Avail Use%', ''.join(
    title.rjust(18) for title in ('Blocks','Used','Avail'))+' Use%')
start=source.index('            /* No capacity query')
end=source.index('\n        }',start)
source=source[:start]+'            result|=remoteSpace();'+source[end:]
flags=('-Os -D BSD65_SOURCE_TREE -D LONG_ARGS -D FLAT_ARGS -D CMD_df '
       '-D ARG_END=0xb000 -D VFS_REMOTE -C x80/x.cfg '
       'x80/start.s SOURCE x80/lib.c lazy/dfgate.s')
install('df',av(image(cc('df',source,flags,0xaf00),4,entry=0x8000)))
