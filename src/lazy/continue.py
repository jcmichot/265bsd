"""Generate mounted sequential READ continuations within a file record."""
def flow(code,cs,smb):
    code=code.replace('(REG(0x1987)!=0 || REG(0x1989)!=(REG(0x664b)&0)) || ','')
    code=code.replace('REG(0x1987)=0;', '').replace('REG(0x1989)=REG(0x664b)&0;', '')
    if cs:
        # Keep a slow or lost frame from monopolizing the emulated CPU.
        code=code.replace('u16 i=9000;', 'u16 i=lance?480:9000;')
        code=code.replace("u8 retries=3;", "u8 retries=lance?6:3;").replace("u8 attempts=3;", "u8 attempts=lance?5:3;")
    if not smb:
        return reuse_handle(code)
    # The first 254 bytes belong to the mapper. The network record lives
    # at $ba00; the private tail is cleared before a recycled inode is used.
    code=code.replace('static u8 session[8], tree[4], peer[4];','static u8 session[8], tree[4];\nstatic u8 peer[4];')
    code=code.replace('static u8 session[8], tree[4];','''
#define session ((u8*)0xbb40)
#define tree ((u8*)0xbb48)
#define fid ((u8*)0xbb4c)
#define mid U16(0xbb5c)
#define nextWindow U16(0xbb5e)
static u8 continuing, moreData;
''').replace('static u8 fid[16];','').replace('length, mid, dialect','length, dialect')
    code=code.replace('    if (!openFile(0) || D(BODY + 52))','    if (!continuing) {\n    if (!openFile(0) || D(BODY + 52))')
    code=code.replace('    while (left) { if(REG(0xc000)==0x83)return 0;\n        want = left > readLimit', '    }\n    while (left) { if(REG(0xc000)==0x83)return 0;\n        want = left > readLimit')
    code=code.replace('    return closeFile();','    return moreData || closeFile();',1)
    if cs:
        code=code.replace('0xb000)', '0xb3c0)').replace('CAP 2304','CAP 1596')
        # A TCP segment can end inside the SMB header. Buffer at most
        # 83 bytes plus one full segment before validating the READ.
        code=code.replace('readLimit=2048;', 'readLimit=4096;')
        code=code.replace('static u8 continuing, moreData;', 'static u8 continuing, moreData;\nstatic u16 received;')
        code=code.replace('length>CAP','length>(commandId==8?4352:CAP)')
        code=code.replace('while(got<length+4){','while(got<length+4 && (length<=CAP || got<84)){')
        code=code.replace('status=D(PDU+8);','received=got; status=D(PDU+8);\n            if(length>CAP && status)return 0;')
        a=code.index('        if (!n || start < 80')
        code=code[:a]+'''        if (!n || start<80 || start>length || n>length-start) return 0;
        if (length>CAP) {
            u16 skip=start+4, bytes, remaining=n;
            if (length-start!=n) return 0;
            for (;;) {
                if(received>skip) {
                    bytes=received-skip;
                    if(bytes>remaining || !chunk(PACKET+skip,bytes))return 0;
                    remaining-=bytes;
                    skip=0;
                } else skip-=received;
                if(!remaining)break;
                received=take(PACKET,CAP);
                if(!received)return 0;
            }
        } else if (!chunk(PDU+start,n))return 0;
'''+code[code.index('        pos += n;',a):]
        code=code.replace('static u32 seq,ack;', '''#define seq (*(u32*)0xbb60)
#define ack (*(u32*)0xbb64)''')
        code=code.replace('static u16 local,remote,iplen;','static u16 remote,iplen;\n#define local (*(u16*)0xbb68)')
        code=code.replace('local=49152u+', 'if(!continuing)local=49152u+')
        code=code.replace('return dial(445)&&login()&&attach();','remote=445;\n    if(continuing)return 1;\n    return dial(445)&&login()&&attach();')
    else:
        code=code.replace('readLimit=4096;', 'readLimit=8192;').replace('4352:CAP','8448:CAP')
        code=code.replace('    if (!connect445())','''    if (continuing)
        return rd(CTRL+3)==0x17 && rd(CTRL+4)==REG(0xbb60) && rd(CTRL+5)==REG(0xbb61);
    if (!connect445())''')
        code=code.replace('    return login() && attach();','''    REG(0xbb60)=rd(CTRL+4);
    REG(0xbb61)=rd(CTRL+5);
    return login() && attach();''')
    code=code.replace('    commandId=255;', '''    continuing=start && nextWindow==U16(0x664c);
    moreData=RECORD->size-start>65536UL;
    if (!continuing) memset(session,0,64);
    commandId=255;''')
    code=code.replace('        remoteStop();','''        if (ok && moreData) {
            nextWindow=U16(0x664c)+1;
            if (transfer(2,id==30?4:2+id,RECORD)) break;
            ok=0;
        }
        remoteStop();''')
    code=code.replace('        readLimit >>= 1;', '''        memset(session,0,64);
        if (!continuing) readLimit >>= 1;
        continuing=0;''')
    return code
