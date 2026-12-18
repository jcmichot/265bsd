/* ar V7 sur PDP-11. Les mots de 16 bits des longs sont en ordre fort,
 * les deux octets de chaque mot en ordre faible. */
#include "lib.h"
#define W(p) (*(u16*)(p))
#define AR_MAGIC 0177545
#define EQ(a,b) (!strcmp(a,b))
typedef struct {
    char name[14];
    u16 date[2];
    u8 uid,gid;
    u16 mode,size[2];
} ArHeader;

static u32 long7(u16 *p){return ((u32)p[0]<<16)|p[1];}
static u8 safeName(const char *s){
    return *s&&!strchr(s,'/')&&!EQ(s,".")&&!EQ(s,"..")&&strlen(s)<=14;
}
static void hex(u16 n){
    u8 i=4;
    while(i--)putchar("0123456789abcdef"[(n>>(4*i))&15]);
}
