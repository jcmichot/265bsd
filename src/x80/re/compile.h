/* Shared V7 regex code. See contrib/v7/sed and LICENSE-Caldera.txt. */
static char *compile(char *expbuf)
{
    int c;
    char *ep, *sp;
    char    neg;
    char *lastep, *cstart;
    int cclcnt;
    int closed;
    char    bracket[NBRA], *bracketp;

    if(!seof || expbuf>=reend-2)return badp;
    if(*cp == seof) {
        cp++;
        return(expbuf);
    }

    ep = expbuf;
    lastep = 0;
    bracketp = bracket;
    closed = numbra = 0;
    sp = cp;
    if (*sp == '^') {
        *ep++ = 1;
        sp++;
    } else {
        *ep++ = 0;
    }
    for (;;) {
        if (ep >= expbuf+ESIZE-2 || ep >= reend-2) {
            cp = sp;
            return(badp);
        }
        if((c = *sp++) == seof) {
            if(bracketp != bracket) {
                cp = sp;
                return(badp);
            }
            cp = sp;
            *ep++ = CEOF;
            return(ep);
        }
        if(c != '*' || !lastep)
            lastep = ep;
        switch (c) {

        case '\\':
            if((c = *sp++) == '(') {
                if(numbra >= NBRA) {
                    cp = sp;
                    return(badp);
                }
                *bracketp++ = numbra;
                *ep++ = CBRA;
                *ep++ = numbra++;
                continue;
            }
            if(c == ')') {
                if(bracketp <= bracket) {
                    cp = sp;
                    return(badp);
                }
                *ep++ = CKET;
                *ep++ = *--bracketp;
                closed |= 1u << (u8)*bracketp;
                continue;
            }

            if(c >= '1' && c <= '9') {
                c-='1';
                if(!(closed & (1u << c)))
                    return(badp);

                *ep++ = CBACK;
                *ep++ = c;
                continue;
            }
            if(!c)return badp;
            if(c == '\n') {
                cp = sp;
                return(badp);
            }
            if(c == 'n') {
                c = '\n';
            }
            goto defchar;

        case '\0': return badp;
        case '\n':
            cp = sp;
            return(badp);

        case '.':
            *ep++ = CDOT;
            continue;

        case '*':
            if (lastep == ep)
                goto defchar;
            if(*lastep==CKET||*lastep==CBRA||*lastep==CDOL) {
                cp = sp;
                return(badp);
            }
            *lastep |= STAR;
            continue;

        case '$':
            if (*sp != seof)
                goto defchar;
            *ep++ = CDOL;
            continue;

        case '[':
            if(ep+17>=expbuf+ESIZE || ep+17>=reend) {
                die("RE too long");
            }

            *ep++ = CCL;

            neg = 0;
            if((c = *sp++) == '^') {
                neg = 1;
                c = *sp++;
            }

            cstart = sp;
            do {
                if(c == '\0') {
                    die(CGMES);
                }
                if (c=='-' && sp>cstart && *sp!=']') {
                    for (c = sp[-2]; c<*sp && c<128; c++)
                        ep[c>>3] |= bittab[c&07];
                }
                if(c == '\\') {
                    if(!*sp)return badp;
                    switch(c = *sp++) {
                        case 'n':
                            c = '\n';
                            break;
                    }
                }

                if(c>=128)die(CGMES);
                ep[c >> 3] |= bittab[c & 07];
            } while((c = *sp++) != ']');

            if(neg)
                for(cclcnt = 0; cclcnt < 16; cclcnt++)
                    ep[cclcnt] ^= -1;
            ep[0] &= 0376;

            ep += 16;

            continue;

        defchar:
        default:
            *ep++ = CCHR;
            *ep++ = c;
        }
    }
}
