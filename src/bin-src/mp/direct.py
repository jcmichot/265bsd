"""RAMWorks instruction selection for cc65 MP1 applications.

Branch and register operations execute in the code bank. Absolute and
indirect accesses run in the process bank. Frequent runtime calls have
short, fixed vectors so that the linker can pack them like ordinary JSRs.
"""
# Two-byte ZP instructions followed by RTS fit the same three bytes
# as a resident JMP. Only operations with no inline stack effects qualify.
access = ["sta ptr1","lda (sp),y","stx ptr1+1","lda (ptr1)","sta ptr1+1",
          "sta (ptr1),y","sta (ptr1)","lda (ptr1),y","stx regsave+1","sta regsave"]
# The main stack holds an active continuation, so never select an
# arbitrary new import merely because it became popular.
leaf_helpers = set("""
    ldaxysp pushax staxysp pushwysp ldaxidx ldax0sp ldaxi stax0sp
    aslax1 pusha0 leaa0sp staxspidx decsp2 ldeaxysp pusheax decax1
    tosaddax pushw subysp pushwidx
""".split())

def vectors(files,local):
    from collections import Counter
    freq=Counter()
    for lines in files.values():
        for line in lines:
            words=line.split()
            if len(words)==2 and words[0]=='jsr' and words[1] in leaf_helpers and words[1] not in local:
                freq[words[1]]+=1
    return [name for name,count in freq.most_common(20)] + access

def encode(op,arg,table,vector_base=0x9ca0):
    instruction = op+' '+arg
    if instruction in access:
        return [f' jsr ${vector_base+3*table.index(instruction):04x}']
    if op=='rts':
        return [' jmp $9b03']
    if op=='jsr' and arg in table:
        return [f' jsr ${vector_base+3*table.index(arg):04x}']
    if op in ('pha','pla','phx','plx','phy','ply','php','plp'):
        return [' jsr $9b06',' '+op]
    if op in ('jsr','jmp') or (arg and not arg.startswith('#') and arg!='a'):
        short=arg.startswith(('(', 'ptr', 'tmp', 'regsave', 'regbank', 'sreg', 'sp'))
        return [' jsr $9b0c' if short else ' jsr $9b00', ' '+op+' '+arg]
    return [' '+op+' '+arg]
