# Decode the network continuation records across BRK buffer boundaries.
# Static scratch avoids consuming the small cc65 software stack.
code=read('bin-src/longargs.h')
code=code.replace('record[17];','record[17];\n    static char joined[267];\n    unsigned length=0;\n    char *item;')
code=code.replace('if (strlen(path) > 47) return 0;\n#ifdef X80_ARGS', '''#ifndef X80_ARGS
    if (strlen(path)>127) return 0;
#endif
#ifdef X80_ARGS''')
start=code.index('        if (!(record[0]')
end=code.index('#ifdef ARG_INODES',start)
code=code[:start]+'''        item=record+2;
        if (*(u16*)record==65533u) break;
        if (*(u16*)record>=65534u) {
            if (length>252) return 0;
            memcpy(joined+length,item,14);
            length+=14;
            if (*(u16*)record==65535u) continue;
            joined[length]=0;
            item=joined;
            length=0;
        }
        if (!(record[0] | record[1])) continue;
        if (*item=='.' && *pattern!='.') continue;
        if ((*pattern=='*' && !pattern[1]) || match(pattern,item)) {
            if (!push_word(slash ? arg : 0,item)) return 0;
'''+code[end:]
(out/'longargs.h').write_text(code)
(out/'extended.c').write_text(read('x80/lib.c').replace('../bin-src/longargs.h','longargs.h'))
code=code.replace('strcpy(PATH, path);\n    FD = 3;', '''if (strlen(path)>47) { strcpy(BUF,path); FD=7; }
    else { strcpy(PATH,path); FD=3; }''')
(out/'longargs.h').write_text(code)
