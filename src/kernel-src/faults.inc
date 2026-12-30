/* Slow path only. This module replaces the low half of PROC after
 * suspend, never during an IRQ, a VFS operation or an ordinary malloc.
 * Use private scratch so a signal or a pipe cannot consume the report. */
#pragma code-name ("FAULT")
#pragma rodata-name ("FAULTRO")
#pragma data-name ("FAULTDATA")
extern u8 *sink;
static char report[160]={0};
static u8 used=0;

static void appendChar(char ch){
    if(used<sizeof(report)-1)report[used++]=ch;
}
static void appendText(const char *s){
    while(*s)appendChar(*s++);
}
static void decimal(u16 n,u8 width){
    if(n>=10||width>1)decimal(n/10,width?width-1:0);
    appendChar('0'+n%10);
}
static void address(u16 a){
    u8 i;
    appendChar('$');
    for(i=0;i<4;i++){
        appendChar("0123456789ABCDEF"[a>>12]);
        a<<=4;
    }
}
#define putchar appendChar
#define dec80 decimal
#include "x80/calendar.h"
#undef dec80
#undef putchar

static void publish(void){
    u8 *capture=sink,page=paging;
    u16 dest=output,ino;
    appendChar(10);
    report[used]=0;
    sink=0;output=0;paging=0;
    text(report);
    flush();
    ino=fs->find("/var/log/messages");
    if(!ino)ino=fs->create("/var/log/messages",0);
    if(!ino||ino>8192||(fs->mode(ino)&0170000)!=REGULAR||
       fs->write(ino,fs->size(ino),report,used)!=used)
        text("memory: cannot append /var/log/messages\n");
    sink=capture;output=dest;paging=page;
}

/* Return a fatal signal, or zero to preserve the original exit status.
 * Traverse only after an exceptional trap or an exit with a live heap.
 * Check every address before reading it, including links on exit. */
u8 faultBody(void){
    u16 p=HEAD,tail=BASE,n=0,blocks=0,bytes=0;
    u8 why=REG(0xe0f3),sig=6,i;
    const char *description="heap metadata corrupt";
    u32 t;
    used=0;
    RTC->readWall=1;
    sampleClock();
    t=RTC->active?(RTC->wall?RTC->wall:RTC->boot+RTC->last):RTC->boot;
    if(t&&RTC->boot){calendar80(t,1);appendText(" UTC ");}
    else appendText("[clock unavailable] ");
    appendText("pid ");decimal(publicPid[pid],1);appendText(" (");
    for(i=0;i<11 && tasks[pid].name[i];i++){
        char c=tasks[pid].name[i];
        appendChar(c>=32&&c<127?c:'?');
    }
    appendText("): ");
    if(why==11){
        sig=11;
        appendText("stack overflow at $0100");
    }else if(why==2||why==3){
        appendText(why==3?"double free":OP==3?"invalid realloc":"invalid free");
        appendText(" at ");address(A+2);
    }else{
        if(BASE<0x8000u||BASE>BRK||BRK>END||FLOOR<BASE||FLOOR>BRK)goto damaged;
        while(p){
            n=0;
            if(p<tail||p>END-9||SIZE(p)<5||p+9>BRK||SIZE(p)>BRK-p-4)goto damaged;
            n=SIZE(p)-4;
            tail=p+8+n;
            if(WORD(p+4)!=0x5aa5){description="heap underflow";goto damaged;}
            if(WORD(tail-2)!=0xa55a){description="heap overflow";goto damaged;}
            bytes+=n;blocks++;
            p=NEXT(p);
        }
        if(why==1){
            REG(0xe0f7)++;
            sig=0;
            appendText("memory leak, ");decimal(blocks,1);
            appendText(" blocks, ");decimal(bytes,1);appendText(" bytes");
        }else{
damaged:
            if(why==1)REG(0xe0f4)++;
            appendText(description);appendChar(32);address(n?p+6:p);
            if(n){appendText(", ");decimal(n,1);appendText(" B");}
        }
    }
    if(sig){appendText(", signal ");decimal(sig,1);}
    publish();
    return sig;
}
