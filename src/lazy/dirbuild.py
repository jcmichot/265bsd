# Reuse the same protocol implementations in the VFS directory reader.
# The suspended caller owns the console, so emit records only.
def directory_reader(code,cs,smb,proto):
    cut=code.index('static u8 browsing' if cs else 'static u8 parentId')
    end=code.index('\n}',code.index('static u8 addEntry(' if cs else 'static u8 entry('))+2
    tail=code[end:]
    if cs:
        tail=tail[:tail.index('#ifdef SMB\n\n#define KIND')]
    else:
        tail=tail[:tail.index('static u8 nfsSpec')]+'\n#endif\n'
    tail=tail.replace('!n3Describe(name, len)','!addEntry(name,0,0)')
    prefix=code[:cut]
    if cs:
        prefix+='Xapi *os;\n'
    name=('c' if cs else '')+proto+'dir'
    source=prefix+read(out/'dirhead.inc').replace('appendName(',('addEntry(' if cs else 'entry('))
    source+=tail+read(out/'dirtail.inc').replace('appendName(',('addEntry(' if cs else 'entry('))
    source+=('u8 entry(void){os=(Xapi*)0x6494;' if cs else 'u8 client(void){')+'return readNames();}\n'
    if smb and not cs:
        source='#define SMB\n'+source
    overlay(name,source,cs,smb)
