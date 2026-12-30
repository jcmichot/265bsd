/* Indexed strings live in immutable MP1 pages. Consumers use them immediately. */
extern unsigned __fastcall__ mp_word(unsigned);
extern unsigned char __fastcall__ brk65(unsigned char);
static char message[256];
char *cold_text(const char *handle)
{
    unsigned offset = (unsigned)handle;
    unsigned *dst = (unsigned *)message;
    unsigned word;
    if (!offset) return 0;
    do {
        word = mp_word(offset++);
        *dst++ = word;
    } while ((word & 255) && (word >> 8) && dst < (unsigned *)(message+256));
    return message;
}

/* Single fixed-size slot for Readline repeat. Reject nested use. */
static char scratch[65];
static char busy;
char *fastalloc(unsigned size)
{
    if (busy || size > sizeof scratch) return 0;
    busy = 1;
    return scratch;
}
void fastfree(char *block)
{
    if (block == scratch) busy = 0;
}

/* Private shadow RAM, monotonic byte offsets. Zero is the null handle. */
static unsigned next_far = 0x6000;
unsigned faralloc(unsigned size)
{
    unsigned base = next_far;
    if (!size || size > 0x6200-base) return 0;
    next_far += size;
    return base;
}
#define ADDRESS (*(volatile unsigned *)0x9f04)
#define VALUE (*(volatile unsigned char *)0x9f80)
unsigned char far_get(unsigned addr)
{
    ADDRESS = addr;
    brk65(116);
    return VALUE;
}
void far_put(unsigned addr,int value)
{
    ADDRESS = addr;
    VALUE = value;
    brk65(117);
}
