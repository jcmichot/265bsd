def timestamps(code,cs,smb):
    """Preserve the server's modification time before reusing its reply."""
    if not cs:
        code=code.replace('#include "smb.inc"',read('net3/smb.inc')).replace('#include "backend.inc"',read('lazy/backend.inc'))
    call='addEntry' if cs else 'entry'
    if smb:
        code='#define DATE_SMB\n'+code
        code=code.replace('if (strcmp(name, ".")', 'filetime(r+24);\n                if (strcmp(name, ".")')
    if not smb or not cs:
        code=code.replace('return '+call+'(name, attr[3]', 'modified=((u32)n3Word(attr+68)<<16)|n3Word(attr+70);\n    return '+call+'(name, attr[3]')
    # Separate listings from mount to keep the RX frame outside BSS.
    return code[:code.index('return listOne(arg);')]+"""return listOne(arg);
    return 1;
}
"""

def pendingReads(code,cs):
    start=code.index('    {',code.index('PACKET[3] = bytes;'))
    end=code.index('static u8 success(',start)
    return ('#define READ_CS\n' if cs else '')+code[:start]+read('lazy/pending.inc')+code[end:]
