/* GNU nano 1.0.9 tiny, 2.65BSD X80 adaptation, 2026-12-26.
 * Copyright (C) 1999 Chris Allegretta. GPL-2.0-or-later, see COPYING.
 * The paged buffer and console primitives are shared with the WIP3 port.
 */
/* Logical byte offsets, including the point and the mark, are 24-bit.
 * The two spans occupy [0,gap) and [gap+(Position)CAPACITY-length,CAPACITY).
 * Only offsets inside a frame and bounded transfers use 16-bit integers. */
#include "bridge.h"
typedef unsigned char u8;
typedef unsigned short u16;
#include "../x80/fastalloc.h"
extern void service(void);
typedef unsigned _BitInt(24) Position;
#define MISS 255
#define LINES 20
#define ROWLEN 80
#define SLOTS 2
#define NONE 65535u
static Position length,gap,top;
/* Exclusive X80 scratch, also used by as and ld outside this command.
 * Directory entries are biased by one. Zero denotes an unused sector. */
#define backing ((u16*)0x0a00)
static u16 ids[SLOTS],allocated;
static u8 dirty,pending[SLOTS];
static char *frames[SLOTS],*active;
static Position clipped;

static u16 activeId;
static const char *status;
static Position rowpos[LINES+1],start,end;
#define line ((u8*)0x8000)
static u8 valid,prior,redraw,mode;
static Position point,mark;
static u8 marked,keep,done;
#define filename ((const char*)BOX->name)
#define MESSAGE 21

static u8 call(u8 op){
    if(BOX->error)return 0;
    BOX->op=op;
    service();
    return BOX->result;
}
static u8 key(void){call(KEY);return BOX->key;}
static u8 transfer(u8 op,Position offset,char *p,u16 n){
    BOX->address=(u16)p;
    BOX->offset=offset;
    BOX->count=n;
    return call(op);
}
/* Dense backing numbers let the faralloc interface grow in write order
 * even when a newly typed prefix occupies a low physical page. */
static char *frame(u16 id,u8 writing){
    u8 i;u16 prev;
    /* The other frame is the only possible victim while copying. */
    i=ids[0]==id?0:1;
    if(ids[i]!=id){
        i=(activeId==ids[0]);
        prev=ids[i];
        BOX->address=(u16)frames[i];
        if(pending[i]){
            if(!backing[prev])backing[prev]=++allocated;
            BOX->page=backing[prev]-1;
            call(SPILL);
        }
        if(backing[id]){
            BOX->page=backing[id]-1;
            call(FETCH);
        }
        ids[i]=id;
        pending[i]=0;
    }
    if(writing)pending[i]=1;
    activeId=id;
    active=frames[i];
    return active;
}
static Position physical(Position pos){return pos<gap?pos:pos+(Position)CAPACITY-length;}
static char get(Position pos){
    Position a=physical(pos);
    if((a>>9)!=activeId)frame(a>>9,0);
    return active[a&511];
}
static void put(Position pos,char value){
    Position a=physical(pos);
    frame(a>>9,1)[a&511]=value;
}
/* A whole page travels by exchanging directory entries, even if dirty.
 * For a fragment the next frame() call keeps the source pinned. */
static void relocate(u16 from,u16 to){
    u8 i;
    u16 t=backing[from];
    backing[from]=backing[to];backing[to]=t;
    for(i=0;i<SLOTS;i++){
        if(ids[i]==from)ids[i]=to;
        else if(ids[i]==to)ids[i]=from;
    }
    activeId=NONE;
    BOX->swaps++;
}
static void fragment(u16 src,u16 off,u16 dst,u16 at,u16 n){
    char *s=frame(src,0)+off;
    char *d=frame(dst,1)+at;
    __builtin_memcpy(d,s,n);
}
static void move(Position dest){
    while(gap!=dest && !BOX->error){
        Position a,b,n;u16 bound;
        if(gap<dest){
            a=gap+(Position)CAPACITY-length;b=gap;n=dest-gap;
            bound=512-(a&511);if(n>bound)n=bound;
            bound=512-(b&511);if(n>bound)n=bound;
            gap+=n;
        }else{
            a=gap;b=gap+(Position)CAPACITY-length;n=gap-dest;
            bound=((a-1)&511)+1;if(n>bound)n=bound;
            bound=((b-1)&511)+1;if(n>bound)n=bound;
            gap-=n;a-=n;b-=n;
        }
        if(n==512)relocate(a>>9,b>>9);
        else fragment(a>>9,a&511,b>>9,b&511,n);
    }
}
static Position bol(Position p){
    while(p && get(p-1)!=10)--p;
    return p;
}
static Position eol(Position p){
    while(p<length && get(p)!=10)++p;
    return p;
}
static void focus(void){
    Position p;
    if(valid && point>=start && point<=end)return;
    start=bol(point);
    p=start;
    while(p<length){
        char ch=get(p);
        if(ch==10)break;
        if(p-start<128)line[p-start]=ch;
        ++p;
    }
    end=p;valid=1;
}
static void changed(void){
    if(!dirty)mode=1;
    dirty=1;
}
static void insert(const char *s,u16 n){
    u16 i;
    if(!n)return;
    if(n>(Position)MAXTEXT-length){status="Buffer full";return;}
    move(point);
    if(marked && mark>point)mark+=n;
    if(valid && n==1 && point>=start && point<=end && *s!=10 && end-start<127){
        for(i=end-start;i>point-start;i--)line[i]=line[i-1];
        line[point-start]=*s;
        ++end;
    }else valid=0;
    for(i=0;i<n;i++)if(s[i]==10){redraw=1;break;}
    while(n--){
        frame(gap>>9,1)[gap&511]=*s++;
        ++gap;++length;
    }
    point=gap;
    changed();
}
static void removeText(Position pos,Position n){
    if(!n || pos>length || n>length-pos)return;
    move(pos);
    if(marked && mark>pos)mark=mark<pos+n?pos:mark-n;
    if(!valid || pos<start || pos+n>end)redraw=1;
    length-=n;point=pos;valid=0;
    changed();
}
/* Clipboard shares the faralloc pool, but never aliases text pages. */
static void regionTransfer(Position p,Position left,u8 paste){
    Position k=paste?0:clipped;
    while(left && !BOX->error){
        Position a=paste?p:physical(p);
        u16 n=512-(a&511),room=512-(k&511);
        if(n>room)n=room;
        if(!paste && p<gap && gap-p<n)n=gap-p;
        if(left<n)n=left;
        /* Without RAMWorks the 240-byte bank table is unused. Store the
         * prefix here, even when a later cut appends more than 240 bytes. */
        if(BOX->banks<=1 && k<240){
            char *clip=(char*)0x0f02+(u8)k;
            char *text=frame(a>>9,paste)+(a&511);
            if(n>240-k)n=240-k;
            if(paste)__builtin_memcpy(text,clip,n);
            else __builtin_memcpy(clip,text,n);
        }else if(paste)fragment(TEXT_PAGES+(k>>9),k&511,a>>9,a&511,n);
        else fragment(a>>9,a&511,TEXT_PAGES+(k>>9),k&511,n);
        left-=n;p+=n;k+=n;
    }
}
/* cut.c, tiny mode. Successive Ctrl-K commands append whole lines.
 * In place of a linked cutbuffer, use a dedicated range of faralloc IDs. */
static void do_cut_text(void){
    Position a=start,b=end+(end<length);
    if(marked){
        a=point<mark?point:mark;
        b=point>mark?point:mark;
        keep=0;
    }
    if(!keep)clipped=0;
    if(b-a>(Position)MAXCLIP-clipped){status="Cutbuffer full";return;}
    if(a==b)return;
    regionTransfer(a,b-a,0);
    if(BOX->error)return;
    clipped+=b-a;

    marked=0;
    keep=1;
    removeText(a,b-a);
}
static void yank(void){
    if(!clipped)return;
    if(clipped>(Position)MAXTEXT-length){status="Buffer full";return;}
    move(point);
    regionTransfer(gap,clipped,1);
    if(marked && mark>point)mark+=clipped;
    gap+=clipped;length+=clipped;point=gap;
    valid=0;redraw=1;changed();
}
static void vertical(u8 down){
    Position col,a,b;
    focus();
    col=point-start;
    if(down){if(end==length)return;a=end+1;b=eol(a);}
    else {if(!start)return;b=start-1;a=bol(b);}
    point=a+(col>b-a?b-a:col);
}
static void pageMove(u8 down){
    u8 n=LINES-1;
    Position p=bol(point);
    while(n--){
        if(down){Position b=eol(p);if(b==length)break;p=b+1;}
        else {if(!p)break;p=bol(p-1);}
    }
    top=point=p;redraw=1;
}
static void blank(void){
    u8 i=0;
    do ROW[i++]=160;while(i<80);
}
static void show(u8 y){BOX->page=y;call(SHOW);}
/* Enhanced //e alternates use codes $60..$7F for inverse lowercase. */
static u8 inverse(u8 c){return c>=64 && c<96?c-64:c;}
static void label(u8 y,const char *s,u8 reverse){
    u8 i=0;
    blank();
    while(*s && i<80){
        u8 c=*s++;
        ROW[i++]=reverse?inverse(c):(c|128);
    }
    show(y);
}
/* Only redraw the current and previous cursor lines on ordinary motion.
 * A non-structural edit shifts the cached starts of subsequent rows. */
static Position render(u8 y,Position p,u8 selected){
    Position stop;u8 col=0;
    u8 x=0,c,step;
    blank();
    if(p<=length){
        stop=selected?end:length;
        if(selected && point-start>8){
            /* Account for tabs before choosing a horizontal viewport. */
            u8 width=0;

            p=point;
            while(p>start && width<68){
                --p;
                width+=get(p)==9?8:1;
            }
        }
        while(p<=stop && x<80){
            c=p==stop?' ':selected && p-start<128?line[p-start]:get(p);
            if(c==10)break;
            step=c==9?8-(col&7):1;
            if(c<32 || c>126)c=' ';
            ROW[x++]=(selected && p==point)?inverse(c):c|128;
            col+=step;
            if(step>1)x+=step-1;
            p++;
        }
        if(!selected && p<=length)stop=eol(p);
        if(p<=stop && x>=80)ROW[79]='>'|128;
        p=stop+1;
    }
    show(y+1);
    return p;
}
static void display(void){
    u8 i,y=0;
    Position p,delta;
    focus();
    if(start<top || top>length || (top && get(top-1)!=10)){top=start;redraw=1;}
    if(!redraw){
        for(y=0;y<LINES && rowpos[y]!=start;y++){}
        if(y==LINES || (prior!=y && dirty && rowpos[prior]>length))redraw=1;
        else{
            delta=end+1-rowpos[y+1];
            if(delta && prior!=y)redraw=1;
            else{
                if(delta)for(i=y+1;i<=LINES;i++)rowpos[i]+=delta;
                if(prior!=y)render(prior,rowpos[prior],0);
                render(y,start,1);
            }
        }
    }
    if(redraw){
        /* The old EOF is also the new line start after Return.
         * Render from the existing top before checking visibility. */
        for(;;){
            p=top;y=LINES;
            for(i=0;i<LINES;i++){
                rowpos[i]=p;
                if(p==start)y=i;
                p=render(i,p,p==start);
            }
            rowpos[LINES]=p;
            if(y<LINES)break;
            /* Scroll one row on a split at the bottom of the screen. */
            top = start == p ? rowpos[1] : start;
        }
        redraw=0;
    }
    prior=y;
    if(mode){
        u8 i=0;
        const char *s=" GNU nano 1.0.9    File: ";
        blank();
        while(*s)ROW[i++]=inverse(*s++);
        s=filename;
        while(*s && i<70)ROW[i++]=inverse(*s++);
        if(dirty){
            s="Modified";i=72;
            while(*s)ROW[i++]=inverse(*s++);
        }
        show(0);
        mode=0;
    }
    if(status){label(MESSAGE,status,0);status=0;}
}
static void total_refresh(void){
    label(22,"^O WriteOut    ^W Where Is    ^Y Prev Page    ^K Cut Text    ^R Read File",0);
    label(23,"^X Exit        ^\\ Replace     ^V Next Page    ^U UnCut Txt   ^_ Goto Line",0);
    redraw=mode=1;
}
static char pattern[48],replacement[48];
static u8 plen;
static u8 prompt(const char *title,char *s){
    u8 c,n=0;
    label(MESSAGE,title,0);
    for(;;){
        c=key();
        if(c==3 || c==7){status="Cancelled";s[0]=0;return MISS;}
        if(c==13 || c==10 || c==27)break;
        if(c==8 || c==127){if(n)n--;}
        else if(c>=32 && c<127 && n<47)s[n++]=c;
        s[n]=0;
        label(MESSAGE,s,0);
    }
    s[n]=0;
    return n;
}
static u8 findText(u8 reverse){
    Position p=point;
    u8 i;
    for(;;){
        if(reverse){if(!p)break;--p;}
        if(length-p>=plen){
            for(i=0;i<plen && get(p+i)==pattern[i];i++){}
            if(i==plen){point=reverse?p:p+plen;return 1;}
        }
        if(!reverse){if(p==length)break;++p;}
    }
    return 0;
}
static void search(u8 reverse,u8 repeat){
    if(!repeat){
        plen=prompt(reverse?"Reverse search":"Search",pattern);
        if(plen==MISS){plen=0;return;}
    }
    if(!plen){status="No pattern";return;}
    status=findText(reverse)?"Found":"Not found";
}
static void replaceAll(u8 ask){
    u8 count,c;
    plen=prompt("Replace string",pattern);
    if(plen==MISS || !plen){plen=0;return;}
    count=prompt("With",replacement);
    if(count==MISS)return;
    while(!BOX->error && findText(0)){
        if(ask){
            status="Replace? y n ! q";
            display();
            c=key();
            if(c=='n' || c=='N')continue;
            if(c=='!' || c=='a' || c=='A')ask=0;
            else if(c!='y')break;
        }
        if(count>(Position)MAXTEXT-(length-plen)){status="Buffer full";return;}
        removeText(point-plen,plen);
        insert(replacement,count);
        redraw=1;
    }
    status="Replaced";
}
static void save(void){
    Position pos=0,n,a;
    
    /* Combine both spans into one V7 write for a one-sector document. */
    if(length<=512)move(length);
    if(!call(CREATE)){status="Save failed";return;}
    while(pos<length){
        char *data;
        a=physical(pos);
        u16 room=512-(a&511);
        n=(pos<gap?gap:length)-pos;
        data=frame(a>>9,0)+(a&511);
        /* frame() pins the last sector. If the next sector is adjacent
         * in MAIN, commit both with one V7 inode/size update. */
        if(n>room){
            if(frame((a>>9)+1,0)==data+room){
                room+=512;
                BOX->pairs++;
            }
            if(n>room)n=room;
        }
        if(BOX->error || !transfer(WRITE,pos,data,n))goto fail;
        pos+=n;
    }
    if(!call(COMMIT))goto fail;
    dirty=0;mode=1;status="Saved";return;
fail:
    call(ABORT);status="Write error";
}
/* Read directly into unused space. Publish offsets only after the last
 * successful read. Embedded NUL is data and renders as a blank. */
static u8 load(Position dest,Position size){
    Position pos=0;
    while(pos<size){
        u16 n=512-(dest&511);
        if(n>size-pos)n=size-pos;
        if(!transfer(READ,pos,frame(dest>>9,1)+(dest&511),n))return 0;
        pos+=n;dest+=n;
    }
    return 1;
}
static void do_insertfile(void){
    Position n;
    u8 k=prompt("Read File",replacement);
    if(!k || k==MISS)return;
    BOX->address=(u16)replacement;
    status="Read failed";
    if(!call(OPEN_INSERT))return;
    if(BOX->size>MAXTEXT-length){status="Buffer full";return;}
    n=BOX->size;
    move(point);
    if(!load(gap,n))return;
    status="Read OK";
    if(!n)return;
    if(marked && mark>point)mark+=n;
    gap+=n;point=gap;length+=n;
    valid=0;redraw=1;changed();
}
#include "nano-ui.inc"

__attribute__((section(".first"),used))
void engine(void){
    u16 i;
    fastinit();
    for(i=0;i<SLOTS;i++){
        frames[i]=fastalloc(512);
        if(!frames[i]){BOX->error=1;return;}
        ids[i]=NONE;
    }
    BOX->slots=SLOTS;
    activeId=NONE;
    for(i=0;i<TEXT_PAGES+CLIP_PAGES;i++)backing[i]=0;
    length=BOX->size;
    if(!load(CAPACITY-length,length)){BOX->error=1;return;}
    total_refresh();
    status="Ready";
    /* The enhanced //e decodes inverse lowercase as flashing punctuation
     * unless ALTCHARSET is enabled. Preserve the caller's display mode. */
    u8 previousCharset = *(volatile u8 *)0xc01e;
    *(volatile u8 *)0xc00f = 0;
    while(!BOX->error){
        display();
        if(BOX->error || !command(key()))break;
    }
    if (!(previousCharset & 0x80))
        *(volatile u8 *)0xc00e = 0;
}
