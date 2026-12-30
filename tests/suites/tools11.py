"""Generate LLVM-only copies. The original cc65 build remains unchanged."""
def prepare(w,jobs):
    x=w/'x80'
    # Keep the regular-expression engine in the same X80-20 program.
    req=x/'re/request.h'
    req.write_text(req.read_text().replace('#define request ((Request*)0x81f6)','extern Request awk_request;\n#define request (&awk_request)'))
    engine=x/'re/service.c'
    engine.write_text(engine.read_text().replace('u8 runRE(void)', 'Request awk_request;\nu8 rx(void)'))
    jobs['awk']=['-DRAW_ARGS','-DEXTENDED','x80/awk.c','x80/re/service.c']
    # The extended X80 loader owns $7100. Keep sed scratch in its
    # interpreter image rather than aliasing a page of executable code.
    h=x/'sed/runtime.h'
    h.write_text(h.read_text().replace('#define genbuf ((char*)0x7100)','static char genbuf[LBSIZE+2];'))
