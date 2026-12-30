/* Console only. Never pass passwords to Readline, history or argv. */
#include <string.h>
static u8 read_field(char *s,u8 capacity,u8 echo)
{
    u8 n=0,c,invalid=0;
    u8 cursor=echo && !*os->monitor->serial;
    for(;;){
        os->refresh();
        /* Apple80 uses the shell cursor. plot leaves the logical position
         * unchanged. Serial terminals handle their own cursor. */
        if(cursor)os->plot(0xdf);
#ifdef GETTY_WAIT
        /* Only leave an empty local login prompt. Never save credentials. */
        if(cursor&&!n&&REG(0x68da)){
            REG(0x311)=1;
            while(!(REG(0xc000)&128)){
                if((int)(*(volatile u16*)0x3e7-*(volatile u16*)0x68db)>=0){
                    REG(0x311)=0;
                    os->consoleLine[0]=0;
                    os->arguments=os->consoleLine;
                    os->command="/lib/d";
                    os->monitor->m->refresh=7;
                    return 0;
                }
            }
            REG(0x311)=0;
        }
#endif
        c=os->getkey();
        if(cursor)os->plot(0xa0);
        if(c==13 || c==10)break;
        if(c==3 || c==4 || c==27){invalid=1;break;}
        if(c==8 || c==127){
            if(n){s[--n]=0;if(echo)putchar(8);}
        }else if(c==21){
            while(n){s[--n]=0;if(echo)putchar(8);}
        }else if(c>=32 && c<127){
            if(n+1>=capacity){invalid=1;continue;}
            if(echo)putchar(c);
            s[n++]=c;
        }
    }
    putchar(10);
    s[n]=0;
    return n && !invalid;
}
