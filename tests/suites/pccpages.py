"""Private LLVM page maps. Keep the low PCC state intact across command chains."""
import re,subprocess
# Each string describes one V7-backed, read-only page. The K&R LR engine
# reserves the last 1024 bytes for its input stream.
maps={
 'pcc':(4608,['driver_body','source expand','define guard invoke']), 
 'cca':(4608,['driver_body','source expand','guardExpr guardAtom','define invoke logicalLine stripComments']),
 'pcc2':(3584,['gen','bind65 layout dataValues recordType','address binary65 cases65 kind member init65','string65 recordCopy']),
 'pccg16':(4096,['gen','bind65 layout','address binary65 cases65 kind member','string65 recordCopy nameIO equalAt lookup constant','recordType init65 sequence dataValues']),
 'pca1':(6144,['lex reduce65','invocation declareAnsi convertActual signatureTypes sigAt sigWrite sigSave findSig spelling']),
 'pca16':(6656,['lex invocation declareAnsi convertActual','reduce65','stackSpill stackFill stackIO sourceBlock node sigAt sigWrite sigSave findSig spelling table signatureTypes']),
 'pcc16':(5632,['lex invocation spelling','reduce65','parse65 table node sourceBlock needsLong action savePage']),
 'pcaw':(2048,['decimal','lowerArithmetic binaryResult unaryResult','lowerExpr lower','actuals wideSave promote declare']),
 'pca2':(3584,['gen','bindImpl recordImpl layout','genLeaf','kindImpl addressImpl casesImpl','callStep binary65 expressionImpl','stringImpl executionChar constant init65 dataValues']),
 'pcag16':(4096,['gen','bindImpl layout','genLeaf','kindImpl addressImpl casesImpl','callStep binary65','stringImpl executionChar constant init65 dataValues recordImpl','expressionImpl','nameIO equalAt lookup member string65 cases65 sourceBlock']),
}


def generate(work,n,source):
    size,sets=maps[n]
    driver=n in ('pcc','cca')
    ceiling=0xbc00 if n=='pcc16' else 0xbdff if driver else 0xc000
    text=subprocess.check_output(['mos-common-clang','-D__fastcall__=','-Ix80','-E','-P',source],cwd=work,text=True)
    # Set aside frames 176..239 for code on machines with 16+ banks.
    # No reduction in the V7-only configuration. The ANSI signature
    # allocator takes its storage from the end of the smaller source pool.
    text=text.replace('>15?240:', '>15?176:')
    if driver:
        # Longjmp targets must be resident even if expansion failed inside
        # a nested include after another code page was loaded.
        text=text.replace('int program(argc, argv)','static int driver_body(argc, argv)')
        text=text.replace('if(setjmp(abortCC)){freePages();return 1;}','')
        assert 'setjmp(abortCC)' not in text
        text=text.replace('0xbdffu',str(ceiling-size)+'u')
        text+='\nint program(int argc,char **argv){if(setjmp(abortCC)){freePages();return 1;}return driver_body(argc,argv);}'
    # Keep page activity distinct from the last cached page. A top-level
    # return to resident code must not force a redundant page transfer.
    pos=text.index('static void freePages')
    folder='lib' if n=='cca' or n.startswith('pca') else 'bin'
    text=text[:pos]+f'''
extern const u16 page_bounds[];
static u8 active_page,loaded_page,valid[9];
static void transfer_code(u8 id,u8 op)
{{
    u8 index=(id-1)*{size//512};
    for(u8 j=0;j<{size//512};j++,index++)
        gate_aux(op,os->monitor->bankmap[12+(index>>4)],0xa0+2*(index&15),
                 (u8*){ceiling-size}+512*j);
}}
static u16 page_ino;
static void fetch_page(u8 id)
{{
    if(id && id!=loaded_page){{
        if(valid[id])transfer_code(id,1);
        else{{
        u16 start=page_bounds[id-1], length=page_bounds[id]-start;
        if(!page_ino)page_ino=gate_find("/{folder}/{n}.ov");
        if(!page_ino||gate_read(page_ino,start,(void*){ceiling-size},length)!=length)
            error65("page read");
        if(*os->banks>15){{transfer_code(id,2);valid[id]=1;}}
        }}
        loaded_page=id;
    }}
    active_page=id;
}}
'''+text[pos:]
    if driver:text=text.replace('error65("page read")','die("page read")')
    if n=='pcaw':
        text=text.replace('0xc000u-fastTop',f'{ceiling-size}u-fastTop')
    for index,functions in enumerate(sets,1):
        for fn in functions.split():
            # Convert only the prototype of the implementation. Preserve
            # old-style declarations on the public forwarding routine.
            pat=r'(?m)^static ([\w]+\s+\*?)'+fn+r'\(([^)\n]*)\)\s*([^{}]*?)\{'
            matches=[m for m in re.finditer(pat,text) if not m.group(3).lstrip().startswith(';')]
            if not matches:continue
            m=matches[-1]
            ret,args,decl=m.groups()
            typ=ret.strip()
            formals=decl.strip().strip(';').replace(';',',') if decl.strip() else args
            formals=formals.replace('u8 op,p','u8 op,u8 p')
            actual=','.join(a.split()[-1].strip('*') for a in args.split(',') if a and a!='void')
            call='' if typ=='void' else typ+' value_result='
            leave='' if typ=='void' else 'return value_result;'
            text=text[:m.start()]+f'''
static {typ} pg_{fn}({formals});
static __attribute__((noinline)) {typ} {fn}({args})
{decl}{{
    u8 prior=active_page;
    fetch_page({index});
    {call}pg_{fn}({actual});
    fetch_page(prior);
    {leave}
}}
static __attribute__((section(".ov{index}"),noinline)) {typ} pg_{fn}({formals}){{
'''+text[m.end():]
    # Recursion within one page does not need another wrapper or a save
    # of the active page on the limited 6502 hardware stack.
    for fn in ['gen','bind65','bindImpl','source','lower','guardExpr','genLeaf']:
        m=re.search(r'section\("\.ov[0-9]+"\),noinline\)\) [^\n]+ pg_'+fn+r'\([^)]*\)\{',text)
        if m:
            stop=text.index('\n}',m.end())
            body=re.sub(r'\b'+fn+r'\(', 'pg_'+fn+'(',text[m.end():stop])
            text=text[:m.end()]+body+text[stop:]
    (work/(n+'-pages.c')).write_text(text)
    return n+'-pages.c'
