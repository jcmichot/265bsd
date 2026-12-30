#include "clock.h"

/* Measure completed output only, excluding any initial seek. */
static u32 recordSize, transferred, started, previous;
static u16 hz;
static u8 progress, discard, irqClock, showing;

static u32 ticks(void){
    os->monitor->sample();
    if(irqClock)return RTC->snapUser+RTC->snapSys+RTC->snapIdle;
    return RTC->last;
}

/* The native 80-column console plots byte 13 as a glyph. Use its
 * cursor directly there. Serial terminals understand a literal CR. */
static void carriageReturn(void){
    if(*os->monitor->tty)putchar(13);
    else *os->cursor-=*os->cursor%80;
}

/* Write a zero-padded fraction without printf or floating point. */
static void fraction(u32 value,u32 scale){
    putchar('.');
    while(scale>1 && value<scale){
        putchar('0');
        scale/=10;
    }
    dec80(value,1);
}

static void diagnostic(const char *message);
static void report(u8 final){
    u32 now,elapsed,rate,part;
    u8 *saved;
    u16 dest;
    if(!progress){
        if(final)diagnostic(0);
        return;
    }
    now=ticks();
    if(!final && now-previous<hz)return;
    elapsed=now-started;
    previous=now;
    if(final)diagnostic(0);
    saved=*os->capture;
    dest=*os->destination;
    *os->capture=0;
    *os->destination=0;
    if(!final){
        if(showing)carriageReturn();
        showing=1;
    }
    dec80(transferred,final?1:10);
    if(final)outs(" bytes transferred in ");
    else{
        outs(" bytes (");
        if(transferred<1000000UL){
            dec80((transferred+500)/1000,4);
            outs(" kB, ");
            dec80((transferred+512)>>10,4);
            outs(" KiB) transferred ");
        }else{
            dec80((transferred/1000UL+500)/1000UL,4);
            outs(" MB, ");
            dec80(((transferred>>10)+512)>>10,4);
            outs(" MiB) transferred ");
        }
    }
    if(elapsed){
        dec80(elapsed/hz,1);
        part=(elapsed%hz)*1000000UL/hz;
        if(final)fraction(part,100000UL);
        else fraction(part/1000,100);
        /* Split before multiplying so large files do not wrap. */
        rate=transferred/elapsed*hz;
        part=transferred%elapsed;
        while(part>4194303UL){part>>=1;elapsed>>=1;}
        rate+=part*hz/elapsed;
        if(final){
            outs(" secs (");
            dec80(rate,1);
            puts80(" bytes/sec)");
        }else{
            outs("s, ");
            dec80(rate/1000,4);
            fraction(rate%1000/100,1);
            outs(" kB/s");
        }
    }else puts80("less than one tick");
    *os->destination=dest;
    *os->capture=saved;
}
