/* Port of Research Unix V7 sed1.c. See contrib/v7/sed and LICENSE-Caldera.txt. */
#include "runtime.h"
char    *trans[040]  = {
    "\\01",
    "\\02",
    "\\03",
    "\\04",
    "\\05",
    "\\06",
    "\\07",
    "<\b-",
    ">\b-",
    "\n",
    "\\13",
    "\\14",
    "\\15",
    "\\16",
    "\\17",
    "\\20",
    "\\21",
    "\\22",
    "\\23",
    "\\24",
    "\\25",
    "\\26",
    "\\27",
    "\\30",
    "\\31",
    "\\32",
    "\\33",
    "\\34",
    "\\35",
    "\\36",
    "\\37"
};
char rub[] = "\177";

u8 run(void){
    char *p1,*p2,*execp;
    Rep *ipc;
    int c;

    switch(setjmp(errors)){case 2:return 0;case 1:return 2;}
    aptr=abuf;hspend=holdsp;
    if(!*os->input){
        if(!fileCount)consoleInput=1;
        else if(fileCount==1&&!strcmp(files[0],"-"))consoleInput=1;
    }
    for(;;) {
        if((execp = gline(linebuf)) == badp) {
            return 0;
        }
        spend = execp;

        for(ipc = ptrspace; ipc->command; ) {
            if(REG(0xc000)==0x83){REG(0xc010)=0;return 130;}

            p1 = ipc->ad1;
            p2 = ipc->ad2;

            if(p1) {

                if(ipc->inar) {
                    if(*p2 == CEND) {
                        p1 = 0;
                    } else if(*p2 == CLNUM) {
                        c = p2[1];
                        if(lnum > tlno[c]) {
                            ipc->inar = 0;
                            if(ipc->negfl)
                                goto yes;
                            ipc++;
                            continue;
                        }
                        if(lnum == tlno[c]) {
                            ipc->inar = 0;
                        }
                    } else if(match(p2, 0)) {
                        ipc->inar = 0;
                    }
                } else if(*p1 == CEND) {
                    if(!dolflag) {
                        if(ipc->negfl)
                            goto yes;
                        ipc++;
                        continue;
                    }

                } else if(*p1 == CLNUM) {
                    c = p1[1];
                    if(lnum != tlno[c]) {
                        if(ipc->negfl)
                            goto yes;
                        ipc++;
                        continue;
                    }
                    if(p2&&(*p2!=CLNUM||lnum<tlno[(u8)p2[1]]))ipc->inar=1;
                } else if(match(p1, 0)) {
                    if(p2&&(*p2!=CLNUM||lnum<tlno[(u8)p2[1]]))ipc->inar=1;
                } else {
                    if(ipc->negfl)
                        goto yes;
                    ipc++;
                    continue;
                }
            }

            if(ipc->negfl) {
                ipc++;
                continue;
            }
    yes:
            command(ipc);

            if(delflag)
                break;

            if(jflag) {
                jflag = 0;
                if((ipc = ipc->lb1) == 0) {
                    ipc = ptrspace;
                    break;
                }
            } else
                ipc++;

        }
        if(!nflag && !delflag) {
            putsLine(linebuf);
        }

        if(aptr > abuf) {
            arout();
        }

        delflag = 0;

    }
}
/* The first byte records anchoring. gf resumes after a substitution. */
#include "../re/match.h"
static int substitute(Rep *ipc)
{
    if(match(ipc->re1, 0) == 0) return(0);

    sflag=1;
    do{
        /* A zero-width success must not match again at the same offset. */
        u8 empty=loc1==loc2;
        dosub(ipc->rhs);
        if(empty&&*loc2)loc2++;
    }while(ipc->gfl && *loc2 && match(ipc->re1,1));
    return 1;
}

static void dosub(char *rhsbuf)
{
    char *lp, *sp, *rp;
    int c;

    lp = linebuf;
    sp = genbuf;
    rp = rhsbuf;
    while (lp < loc1)
        *sp++ = *lp++;
    while(c = *rp++) {
        if (c == '&') {
            sp = place(sp, loc1, loc2);
            continue;
        } else if (c&0200 && (c &= 0177) >= '1' && c < NBRA+'1') {
            sp = place(sp, braslist[c-'1'], braelist[c-'1']);
            continue;
        }
        *sp++ = c&0177;
        if (sp > &genbuf[LBSIZE])
            die("output line too long.");
    }
    lp = loc2;
    loc2 = sp - genbuf + linebuf;
    while (*sp++ = *lp++)
        if (sp > &genbuf[LBSIZE]) {
            die("Output line too long.");
        }
    lp = linebuf;
    sp = genbuf;
    while (*lp++ = *sp++);
    spend = lp-1;
}
static char *place(char *asp,char *al1,char *al2)
{
    char *sp, *l1, *l2;

    sp = asp;
    l1 = al1;
    l2 = al2;
    while (l1 < l2) {
        *sp++ = *l1++;
        if (sp > &genbuf[LBSIZE])
            die("Output line too long.");
    }
    return(sp);
}

static void command(Rep *ipc)
{
    int i;
    char    *p1, *p2, *p3;
    char    *execp;

    switch(ipc->command) {

        case ACOM:
            *aptr++ = ipc;
            if(aptr >= &abuf[ABUFSIZE]) {
                die("Too many appends");
            }
            *aptr = 0;
            break;

        case CCOM:
            delflag = 1;
            if(!ipc->inar || dolflag) {
                putsLine(ipc->re1);
            }
            break;
        case DCOM:
            delflag++;
            break;
        case CDCOM:
            p1 = p2 = linebuf;

            while(*p1 != '\n') {
                if(*p1++ == 0) {
                    delflag++;
                    return;
                }
            }

            p1++;
            while(*p2++ = *p1++);
            spend = p2-1;
            jflag++;
            break;

        case EQCOM:
            ultoa(lnum,genbuf,10);putsLine(genbuf);
            break;

        case GCOM:
            p1 = linebuf;
            p2 = holdsp;
            while(*p1++ = *p2++);
            spend = p1-1;
            break;

        case CGCOM:
            if(spend>=lbend)die("pattern space full");
            *spend++ = '\n';
            p1 = spend;
            p2 = holdsp;
            while(*p1++ = *p2++)
                if(p1 > lbend)die("pattern space full");
            spend = p1-1;
            break;

        case HCOM:
            p1 = holdsp;
            p2 = linebuf;
            while(*p1++ = *p2++);
            hspend = p1-1;
            break;

        case CHCOM:
            if(hspend>=hend)die("hold space full");
            *hspend++ = '\n';
            p1 = hspend;
            p2 = linebuf;
            while(*p1++ = *p2++)
                if(p1 > hend)die("hold space full");
            hspend = p1-1;
            break;

        case ICOM:
            putsLine(ipc->re1);
            break;

        case BCOM:
            jflag = 1;
            break;

        case LCOM:
            p1 = linebuf;
            p2 = genbuf;
            genbuf[72] = 0;
            while(*p1)
                if(*p1 >= 040) {
                    if(*p1 == 0177) {
                        p3 = rub;
                        while(*p2++ = *p3++)
                            if(p2 >= lcomend) {
                                *p2 = '\\';
                                putsLine(genbuf);
                                p2 = genbuf;
                            }
                        p2--;
                        p1++;
                        continue;
                    }
                    *p2++ = *p1++;
                    if(p2 >= lcomend) {
                        *p2 = '\\';
                        putsLine(genbuf);
                        p2 = genbuf;
                    }
                } else {
                    p3 = trans[*p1-1];
                    while(*p2++ = *p3++)
                        if(p2 >= lcomend) {
                            *p2 = '\\';
                            putsLine(genbuf);
                            p2 = genbuf;
                        }
                    p2--;
                    p1++;
                }
            *p2 = 0;
            putsLine(genbuf);
            break;

        case NCOM:
            if(!nflag) {
                putsLine(linebuf);
            }

            if(aptr > abuf)
                arout();
            if((execp = gline(linebuf)) == badp) {

                delflag = 1;
                break;
            }
            spend = execp;

            break;
        case CNCOM:
            if(aptr > abuf)
                arout();
            if(spend>=lbend)die("pattern space full");
            *spend++ = '\n';
            if((execp = gline(spend)) == badp) {

                delflag = 1;
                break;
            }
            spend = execp;
            break;

        case PCOM:
            putsLine(linebuf);
            break;
        case CPCOM:
    cpcom:
            for(p1 = linebuf; *p1 != '\n' && *p1 != '\0'; )
                putc(*p1++, stdout);
            putc('\n', stdout);
            break;

        case QCOM:
            if(!nflag) {
                putsLine(linebuf);
            }
            if(aptr > abuf) arout();
            longjmp(errors,2);
        case RCOM:

            *aptr++ = ipc;
            if(aptr >= &abuf[ABUFSIZE])
                die("Too many reads");

            *aptr = 0;

            break;

        case SCOM:
            i = substitute(ipc);
            if(ipc->pfl && i)
                if(ipc->pfl == 1) {
                    putsLine(linebuf);
                }
                else
                    goto cpcom;
            if(i && ipc->fcode)
                goto wcom;
            break;

        case TCOM:
            if(sflag == 0)  break;
            sflag = 0;
            jflag = 1;
            break;

        wcom:
        case WCOM:
            writeLine(ipc->fcode);
            break;
        case XCOM:
            p1 = linebuf;
            p2 = genbuf;
            while(*p2++ = *p1++);
            p1 = holdsp;
            p2 = linebuf;
            while(*p2++ = *p1++);
            spend = p2 - 1;
            p1 = genbuf;
            p2 = holdsp;
            while(*p2++ = *p1++);
            hspend = p2 - 1;
            break;

        case YCOM:
            p1 = linebuf;
            p2 = ipc->re1;
            while(*p1 = p2[*p1&127])    p1++;
            break;
    }

}

