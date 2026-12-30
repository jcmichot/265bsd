#ifndef BSD65_MB_H
#define BSD65_MB_H
/* Cross-compiled foreground API. A far reference is a generation-tagged
 * object number in the high byte and a byte displacement in the low 24. */
typedef unsigned long mbptr;
typedef unsigned (*mbfn)(unsigned);
unsigned long mbfreebytes(void);
mbptr mballoc(unsigned long bytes);
unsigned char mbfree(mbptr base);
mbptr mbcalloc(unsigned long count,unsigned long size);
mbptr mbrealloc(mbptr base,unsigned long bytes);
unsigned long mbsize(mbptr base);
unsigned char mbmove(mbptr to,mbptr from,unsigned long bytes);
unsigned char mbread(mbptr from,void *dst,unsigned count);
unsigned char mbwrite(mbptr to,const void *src,unsigned count);
unsigned mbcall(unsigned module,mbfn entry,unsigned arg);
unsigned char mberror(void);
#endif
