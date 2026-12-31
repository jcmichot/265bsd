def reuse_handle(code):
    # Keep the request buffer separate from the record at $ba00.
    code=code.replace('0xba00u) /* 512 bytes, persistent','0xb800u) /* 512 bytes, persistent')
    code=code.replace('#define WANTED', '''#define priorHandle ((u8*)0xbb40)
static u8 cachedHandle;
#define WANTED''',1)
    code=code.replace('    n3Begin(0);','    if(cachedHandle)return 1;\n    n3Begin(0);')
    start=code.index('    if (!n3Resolve(relative))',code.index('static u8 n3Stream'))
    code=code[:start]+'''    if(cachedHandle)memcpy(N3_FH,priorHandle,65);
    else if(!n3Resolve(relative))return 0;
'''+code[code.index('    n3Begin(6);',start):]
    start=code.index('    nextPage=208;',code.index('    ramPages=0;'))
    code=code[:start]+'''    /* Retry a stale file handle once by walking the path again. */
    cachedHandle=start && *priorHandle && *priorHandle<=64;
again:
'''+code[start:]
    start=code.index('    remoteStop();',start)+len('    remoteStop();')
    return code[:start]+'''
    if(!ok && cachedHandle && REG(0xc000)!=0x83) {
        cachedHandle=0;
        if(!transfer(1,139,INFO))return 0;
        goto again;
    }
    if(ok && !cachedHandle && RECORD->size-start>amount) {
        memcpy(priorHandle,N3_FH,65);
        if(!transfer(2,id==30?4:2+id,RECORD))return 0;
    }
'''+code[start:]
