/* Port of Research Unix V7 sed0.c. See contrib/v7/sed and LICENSE-Caldera.txt. */
#include "compiler.h"
/* Compile one -e or -f stream, preserving labels across streams. */
static void fcomp(void)
{

    char    *p, *op, *tp;

    Rep *pt, *pt1;
    Label   *lpt;

    op = lastre;

    if(rline(linebuf) < 0)  return;
    if(*linebuf == '#') {
        if(linebuf[1] == 'n')
            nflag = 1;
    }
    else {
        cp = linebuf;
        goto comploop;
    }

    for(;;) {
        if(rline(linebuf) < 0)  break;

        cp = linebuf;

comploop:

        while(*cp == ' ' || *cp == '\t')    cp++;
        if(*cp == '\0' || *cp == '#')       continue;
        if(*cp == ';') {
            cp++;
            goto comploop;
        }

        p = address(rep->ad1);
        if(p == badp) {
            die(CGMES);
        }

        if(p == rep->ad1) {
            if(op&&*op!=CLNUM&&*op!=CEND)
                rep->ad1 = op;
            else {
                die("First RE may not be null");
            }
        } else if(p == 0) {
            p = rep->ad1;
            rep->ad1 = 0;
        } else {
            if(*rep->ad1!=CLNUM && *rep->ad1!=CEND)op=rep->ad1;
            if(*cp == ',' || *cp == ';') {
                cp++;
                if((rep->ad2 = p) > reend) {
                    die(TMMES);
                }
                p = address(rep->ad2);
                if(p == badp || p == 0) {
                    die(CGMES);
                }
                if(p == rep->ad2){
                    if(!op)die(CGMES);
                    rep->ad2=op;
                }else if(*rep->ad2!=CLNUM && *rep->ad2!=CEND)op=rep->ad2;

            } else
                rep->ad2 = 0;
        }

        if(p > reend) {
            die("Too much text");
        }

        while(*cp == ' ' || *cp == '\t')    cp++;

swit:
        switch(*cp++) {

            default:
                die("Unrecognized command");

            case '!':
                rep->negfl = 1;
                goto swit;

            case '{':
                rep->command = BCOM;
                rep->negfl = !(rep->negfl);
                if(depth==DEPTH)die("brace depth");
                cmpend[depth++] = &rep->lb1;
                if(++rep >= ptrend) {
                    die("Too many commands");
                }
                rep->ad1 = p;
                if(*cp == '\0') continue;

                goto comploop;

            case '}':
                if(rep->ad1) {
                    die(AD0MES);
                }

                if(--depth < 0) {
                    die("Too many }'s");
                }
                *cmpend[depth] = rep;
                rep->ad1 = p;
                goto comploop;

            case '=':
                rep->command = EQCOM;
                if(rep->ad2) {
                    die(AD1MES);
                }
                break;

            case ':':
                if(rep->ad1) {
                    die(AD0MES);
                }

                cp=skip(cp);

                tp=lab->asc;
                while(*cp && *cp!=';'){
                    if(tp>=lab->asc+8)die(LTL);
                    *tp++=*cp++;
                }
                *tp=0;

                if(lpt = search(lab)) {
                    if(lpt->address) {
                        die("Duplicate labels");
                    }
                } else {
                    lab->chain = 0;
                    lpt = lab;
                    if(++lab >= labend) {
                        die("Too many labels");
                    }
                }
                lpt->address=rep;rep->ad1=p;goto comploop;

            case 'a':
                rep->command = ACOM;
                if(rep->ad2) {
                    die(AD1MES);
                }
                if(*cp == '\\') cp++;
                if(*cp++ != '\n') {
                    die(CGMES);
                }
                rep->re1 = p;
                p = copytext(rep->re1);
                break;
            case 'c':
                rep->command = CCOM;
                if(*cp == '\\') cp++;
                if(*cp++ != ('\n')) {
                    die(CGMES);
                }
                rep->re1 = p;
                p = copytext(rep->re1);
                break;
            case 'i':
                rep->command = ICOM;
                if(rep->ad2) {
                    die(AD1MES);
                }
                if(*cp == '\\') cp++;
                if(*cp++ != ('\n')) {
                    die(CGMES);
                }
                rep->re1 = p;
                p = copytext(rep->re1);
                break;

            case 'g':
                rep->command = GCOM;
                break;

            case 'G':
                rep->command = CGCOM;
                break;

            case 'h':
                rep->command = HCOM;
                break;

            case 'H':
                rep->command = CHCOM;
                break;

            case 't':
                rep->command = TCOM;
                goto jtcommon;

            case 'b':
                rep->command = BCOM;
jtcommon:
                cp=skip(cp);

                if(!*cp||*cp==';') {
                    if(pt = labtab->chain) {
                        while(pt1 = pt->lb1)
                            pt = pt1;
                        pt->lb1 = rep;
                    } else
                        labtab->chain = rep;
                    break;
                }
                tp=lab->asc;
                while(*cp && *cp!=';'){
                    if(tp>=lab->asc+8)die(LTL);
                    *tp++=*cp++;
                }
                *tp=0;

                if(lpt = search(lab)) {
                    if(lpt->address) {
                        rep->lb1 = lpt->address;
                    } else {
                        pt = lpt->chain;
                        while(pt1 = pt->lb1)
                            pt = pt1;
                        pt->lb1 = rep;
                    }
                } else {
                    lab->chain = rep;
                    lab->address = 0;
                    if(++lab >= labend) {
                        die("Too many labels");
                    }
                }
                break;

            case 'n':
                rep->command = NCOM;
                break;

            case 'N':
                rep->command = CNCOM;
                break;

            case 'p':
                rep->command = PCOM;
                break;

            case 'P':
                rep->command = CPCOM;
                break;

            case 'r':
                rep->command = RCOM;
                if(rep->ad2) {
                    die(AD1MES);
                }
                if(*cp++ != ' ') {
                    die(CGMES);
                }
                rep->re1 = p;
                p = copytext(rep->re1);
                break;

            case 'd':
                rep->command = DCOM;
                break;

            case 'D':
                rep->command = CDCOM;
                rep->lb1 = ptrspace;
                break;

            case 'q':
                rep->command = QCOM;
                if(rep->ad2) {
                    die(AD1MES);
                }
                break;

            case 'l':
                rep->command = LCOM;
                break;

            case 's':
                rep->command = SCOM;
                seof = *cp++;
                rep->re1 = p;
                p = compile(rep->re1);
                if(p == badp) {
                    die(CGMES);
                }
                if(p == rep->re1) {
                    if(!op||*op==CLNUM||*op==CEND)die(CGMES);
                    rep->re1 = op;
                } else {
                    op = rep->re1;
                }

                if((rep->rhs = p) > reend) {
                    die(TMMES);
                }

                if((p = compsub(rep->rhs)) == badp) {
                    die(CGMES);
                }
                if(*cp == 'g') {
                    cp++;
                    rep->gfl++;
                } else if(gflag)
                    rep->gfl++;

                if(*cp == 'p') {
                    cp++;
                    rep->pfl = 1;
                }

                if(*cp == 'P') {
                    cp++;
                    rep->pfl = 2;
                }

                if(*cp!='w')break;
                cp++;
                goto writefile;
            case 'w':
                rep->command=WCOM;
writefile:
                if(*cp++!=' ')die(CGMES);
                cp=skip(cp);
                if(!*cp||strlen(cp)>47)die("bad output name");
                rep->fcode=outputFile(cp);
                cp+=strlen(cp);
                break;
            case 'x':
                rep->command = XCOM;
                break;

            case 'y':
                rep->command = YCOM;
                seof = *cp++;
                rep->re1 = p;
                p = ycomp(rep->re1);
                if(p == badp) {
                    die(CGMES);
                }
                if(p > reend) {
                    die(TMMES);
                }
                break;

        }
        if(++rep >= ptrend) {
            die("Too many commands");
        }

        rep->ad1 = p;

        cp=skip(cp);
        if(*cp++ != '\0') {
            if(cp[-1] == ';')
                goto comploop;
            die(CGMES);
        }

    }
    rep->command = 0;
    lastre = op;
}
static char *compsub(char *rhsbuf)
{
    char    *p, *q;

    p = rhsbuf;
    q = cp;
    for(;;) {
        if(p>=reend-1)die(TMMES);
        if((*p = *q++) == '\\') {
            *p = *q++;
            if(!*p)return badp;
            if(*p > numbra + '0' && *p <= '9')
                return(badp);
            *p++ |= 0200;
            continue;
        }
        if(*p == seof) {
            *p++ = '\0';
            cp = q;
            return(p);
        }
        if(*p++ == '\0') {
            return(badp);
        }

    }
}

#include "../re/compile.h"
static char *address(char *expbuf)
{
    char    *rcp;
    long    lno;

    if(expbuf>=reend-3)die(TMMES);
    if(*cp == '$') {
        cp++;
        *expbuf++ = CEND;
        *expbuf++ = CEOF;
        return(expbuf);
    }

    if(*cp == '/') {
        seof = '/';
        cp++;
        return(compile(expbuf));
    }

    rcp = cp;
    lno = 0;

    while(*rcp >= '0' && *rcp <= '9')
        lno = lno*10 + *rcp++ - '0';

    if(rcp > cp) {
        *expbuf++ = CLNUM;
        *expbuf++ = nlno;
        tlno[nlno++] = lno;
        if(nlno >= NLINES) {
            die("Too many line numbers");
        }
        *expbuf++ = CEOF;
        cp = rcp;
        return(expbuf);
    }
    return(0);
}
static char *copytext(char *textbuf)
{
    char    *p, *q;

    p = textbuf;
    q = cp;
    while(*q == '\t' || *q == ' ')  q++;
    for(;;) {

        if(p>=reend-1)die(TMMES);
        if((*p = *q++) == '\\')
            *p = *q++;
        if(*p == '\0') {
            cp = --q;
            return(++p);
        }
        if(*p == '\n') {
            while(*q == '\t' || *q == ' ')  q++;
        }
        p++;
    }
}

static Label *search(Label *ptr)
{
    Label   *rp;

    rp = labtab;
    while(rp < ptr) {
        if(strcmp(rp->asc, ptr->asc) == 0)
            return(rp);
        rp++;
    }

    return(0);
}

static void dechain(void)
{
    Label   *lptr;
    Rep *rptr, *trptr;

    for(lptr = labtab; lptr < lab; lptr++) {

        if(lptr->address == 0) {
            die("Undefined label");
        }

        if(lptr->chain) {
            rptr = lptr->chain;
            while(trptr = rptr->lb1) {
                rptr->lb1 = lptr->address;
                rptr = trptr;
            }
            rptr->lb1 = lptr->address;
        }
    }
}

static char *ycomp(char *expbuf)
{
    char    c, *ep, *tsp;
    char    *sp;

    if(!seof||expbuf+128>reend)return badp;
    ep = expbuf;
    sp = cp;
    for(tsp = cp; *tsp != seof; tsp++) {
        if(!*tsp)return badp;
        if(*tsp=='\\'&&! *++tsp)return badp;
        if(*tsp == '\n')
            return(badp);
    }
    tsp++;

    while((c = *sp++ & 0177) != seof) {
        if(c == '\\' && *sp == 'n') {
            sp++;
            c = '\n';
        }
        if(!*tsp)return badp;
        if((ep[c] = *tsp++) == '\\' && *tsp == 'n') {
            ep[c] = '\n';
            tsp++;
        }
        if(ep[c] == seof || ep[c] == '\0')
            return(badp);
    }
    if(*tsp != seof)
        return(badp);
    cp = ++tsp;

    for(c = 0; !(c & 0200); c++)
        if(ep[c] == 0)
            ep[c] = c;

    return(ep + 0200);
}

/* Arguments are split in place. The shell quotes embedded spaces as
 * byte 31, just as it does for printf. Keep paths outside the overlay. */
static char *arg;
static char *take(void){
    char *start=arg;
    while(*arg&&*arg!=' '){
        if(*arg==31)*arg=' ';
        arg++;
    }
    if(*arg)*arg++=0;
    arg=skip(arg);
    return start;
}
u8 prepare(Xapi *api){
    char *s,*v;
    u8 any=0,options=1;
    os=api;
    if(setjmp(errors))return 2;
    readfn=(u16)vol->read;
    runner=vol->find("/lib/sedrun");
    if(!runner||vol->size(runner)!=0x3300)die("missing /lib/sedrun");
    lab=ltab+1;labend=ltab+LABSIZE;
    rep=ptrspace;ptrend=rep+PTRSIZE;
    rep->ad1=respace;reend=respace+RESIZE;
    arg=skip(os->arguments);
    while(*arg){
        s=take();
        if(options&&*s=='-'&&s[1]){
            if(!strcmp(s,"--")){options=0;continue;}
            while(*++s){
                if(*s=='n'){nflag=1;continue;}
                if(*s=='g'){gflag=1;continue;}
                if(*s!='e'&&*s!='f')die("unknown option");
                if(!s[1]&&!*arg)die("missing script");
                v=s[1]?s+1:take();
                if(*s=='e')expr=v;
                else{
                    expr=0;scriptPos=at=end=0;script=vol->find(v);
                    if(!script)die("cannot open script");
                }
                fcomp();any=1;break;
            }
        }else if(!any){expr=s;fcomp();any=1;options=0;}
        else{
            options=0;
            if(fileCount==42)die("too many files");
            files[fileCount++]=s;
        }
    }
    if(!any)die("usage: sed [-ng] [-e script] [-f file] [input ...]");
    if(depth)die("unclosed group");
    ltab->address=rep;dechain();return 0;
}
