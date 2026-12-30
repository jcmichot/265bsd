"""Conservative post-pass for cc65 output. Never cross a branch target."""
from collections import Counter
import re

# These sequences have balanced hardware stacks and no indirect calls.
# Alternate vectors operate with the guest stack and ZP already selected.
groups = {
    'fuse_test': ('lda (sp),y','dey','ora (sp),y'),
    'fuse_reg': ('sta regsave','stx regsave+1'),
    'fuse_load': ('jsr ldaxysp','jsr ldaxi'),
    'fuse_byte': ('jsr store_pair','','lda (ptr1)'),
    'fuse_add': ('pha','txa','iny','adc (sp),y','tax','pla'),
    'fuse_word': ('jsr load_pair','','','lda (ptr1)'),
}

def helpers():
    yield '.segment "NEAR"'
    for name,seq in groups.items():
        yield name+':'
        for op in seq:
            # Empty slots come from the preceding AX pointer pass.
            if not op:
                continue
            if op in ('jsr store_pair','jsr load_pair'):
                if op=='jsr load_pair':
                    yield ' jsr ldaxysp'
                yield ' sta ptr1'
                yield ' stx ptr1+1'
            else:
                yield ' '+op
        yield ' rts'
    yield '.segment "DIRECT"'

def optimize(files,table):
    counts=Counter()
    # Leave existing vector numbers intact for the paired pointer store.
    for slot,name in zip(range(13,19),groups):
        table[slot]=name
    for lines in files.values():
        ops=[' '.join(l.split()) for l in lines]
        i=0
        while i<len(lines):
            # A label on a later instruction prevents a match. Keep the
            # entry label on the replacement instruction itself.
            label,sep,op=ops[i].partition(': ')
            if not sep:
                op=label
                label=''
            if not op or op.startswith(('.', ';')):
                i+=1
                continue
            prefix=(label+': ' if label else ' ')
            size=1
            for name,seq in groups.items():
                if op==seq[0] and tuple(ops[i+1:i+len(seq)])==seq[1:]:
                    size=len(seq)
                    lines[i]=prefix+'jsr '+name
                    counts[name]+=1
                    break
            else:
                # cc65 stack temporaries are private. After STA the
                # following reload merely sets N/Z. ORA preserves C/V.
                if op in ('sta (sp)','sta (sp),y') and i+1<len(lines) and ops[i+1]=='lda '+op[4:]:
                    lines[i+1]=' ora #$00'
                    counts['stack_reload']+=1
                # Duplicate immediate loads have identical N/Z effects.
                # No volatile object or memory-mapped port is touched.
                if i+1<len(lines) and op==ops[i+1] and re.fullmatch(r'ld[axy] #\$[0-9A-F]{2}',op):
                    size=2
                    counts['duplicate']+=1
                # A following LDA immediate kills both A and N/Z. STZ
                # preserves carry and removes one instruction.
                if op=='lda #$00' and i+2<len(lines) and ops[i+2].startswith('lda #') and re.fullmatch(r'sta (_\w+|ptr1|tmp1|regsave)(\+1)?',ops[i+1]):
                    lines[i]=prefix+'stz '+ops[i+1][4:]
                    size=2
                    counts['zero']+=1
            for j in range(i+1,i+size):
                lines[j]=''
            i+=size
    print('Fused sequences and peepholes',dict(counts))
