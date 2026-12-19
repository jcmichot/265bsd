/* Shared V7 regex code. See contrib/v7/sed and LICENSE-Caldera.txt. */
static int match(char *expbuf,int gf)
{
    char    *p1, *p2, c;

    if(gf) {
        if(*expbuf) return(0);
        /* dosub already published the new pattern space. */
        locs = p1 = loc2;
    } else {
        p1 = linebuf;
        locs = 0;
    }

    p2 = expbuf;
    if(*p2++) {
        loc1 = p1;
        if(*p2 == CCHR && p2[1] != *p1)
            return(0);
        return(advance(p1, p2));
    }

    if(*p2 == CCHR) {
        c = p2[1];
        do {
            if(*p1 != c)
                continue;
            if(advance(p1, p2)) {
                loc1 = p1;
                return(1);
            }
        } while(*p1++);
        return(0);
    }

    do {
        if(advance(p1, p2)) {
            loc1 = p1;
            return(1);
        }
    } while(*p1++);
    return(0);
}
/* A STAR can backtrack recursively. Bound both cc65 stacks. */
static int advanceInner(char *alp,char *aep);
static u8 nesting;
static int advance(char *lp,char *ep){
    int found;
    if(++nesting>12)die("RE nesting");
    found=advanceInner(lp,ep);
    nesting--;
    return found;
}
static int advanceInner(char *alp,char *aep)
{
    char *lp, *ep, *curlp;
    char    c;
    char *bbeg;
    int ct;

    lp = alp;
    ep = aep;
    for (;;) switch (*ep++) {

    case CCHR:
        if (*ep++ == *lp++)
            continue;
        return(0);

    case CDOT:
        if (*lp++)
            continue;
        return(0);

    case CNL:
    case CDOL:
        if (*lp == 0)
            continue;
        return(0);

    case CEOF:
        loc2 = lp;
        return(1);

    case CCL:
        c = *lp++ & 0177;
        if(ep[c>>3] & bittab[c & 07]) {
            ep += 16;
            continue;
        }
        return(0);

    case CBRA:
        braslist[*ep++] = lp;
        continue;

    case CKET:
        braelist[*ep++] = lp;
        continue;

    case CBACK:
        bbeg = braslist[*ep];
        ct = braelist[*ep++] - bbeg;

        if(ecmp(bbeg, lp, ct)) {
            lp += ct;
            continue;
        }
        return(0);

    case CBACK|STAR:
        bbeg = braslist[*ep];
        ct = braelist[*ep++] - bbeg;
        curlp = lp;
        if(!ct)continue;
        while(ecmp(bbeg, lp, ct))
            lp += ct;

        while(lp >= curlp) {
            if(advance(lp, ep)) return(1);
            if(lp==curlp)break;
            lp -= ct;
        }
        return(0);

    case CDOT|STAR:
        curlp = lp;
        while (*lp++);
        goto star;

    case CCHR|STAR:
        curlp = lp;
        while (*lp++ == *ep);
        ep++;
        goto star;

    case CCL|STAR:
        curlp = lp;
        do {
            c = *lp++ & 0177;
        } while(ep[c>>3] & bittab[c & 07]);
        ep += 16;
        goto star;

    star:
        if(--lp == curlp) {
            continue;
        }

        if(*ep == CCHR) {
            c = ep[1];
            do {
                if(*lp != c)
                    continue;
                if(advance(lp, ep))
                    return(1);
            } while(lp-- > curlp);
            return(0);
        }

        if(*ep == CBACK) {
            c = *(braslist[ep[1]]);
            do {
                if(*lp != c)
                    continue;
                if(advance(lp, ep))
                    return(1);
            } while(lp-- > curlp);
            return(0);
        }

        do {
            if(lp == locs)  break;
            if (advance(lp, ep))
                return(1);
        } while (lp-- > curlp);
        return(0);

    default:
        die("bad RE opcode");
    }
}
