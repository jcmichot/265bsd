/* V7 account iteration, native PCC. Each database owns its cursor and
 * its result. dbbyte supplies a buffered byte or -1 at end of file. */
char pwline[256], grline[256], rawline[256];
int pwtab[9], grtab[4], grlist[129];
int field[7];

dbnum(p)
char *p;
{
    int n,c;
    if (!*p) return -1;
    n=0;
    while (*p) {
        c=*p++ - '0';
        if (c<0 || c>9 || n>3276 || (n==3276 && c>7)) return -1;
        n=n*10+c;
    }
    return n;
}

/* Consume a complete record even when overlong or malformed. */
dbline(g)
int g;
{
    char *p;
    int c,n,i,k,bad;
    for (;;) {
        p=pwline;
        if (g) p=grline;
        n=0;
        bad=0;
        for (;;) {
            c=dbbyte(g);
            if (c<0 || c==10) break;
            if (n==255 || c==0) bad=1;
            else p[n++]=c;
        }
        if (c<0 && n==0) return 0;
        if (bad || !n || *p=='#') continue;
        if (p[n-1]==13) n--;
        p[n]=0;
        if (!g) strcpy(rawline,p);
        field[0]=p;
        k=1;
        for (i=0;i<n;i++) {
            if (p[i]==':') {
                p[i]=0;
                if (k==7) bad=1;
                else field[k++]=p+i+1;
            }
        }
        if (bad || !*p) continue;
        if (g && k==4) return 1;
        if (!g && k==7) return 1;
    }
}

dbnext(g)
int g;
{
    int id,gid,n;
    char *p;
    while (dbline(g)) {
        id=dbnum(field[2]);
        if (id<0) continue;
        if (!g) {
            gid=dbnum(field[3]);
            if (gid<0) continue;
            pwtab[0]=field[0];
            pwtab[1]=field[1];
            pwtab[2]=(char *)id;
            pwtab[3]=(char *)gid;
            pwtab[4]=0;
            pwtab[5]="";
            pwtab[6]=field[4];
            pwtab[7]=field[5];
            pwtab[8]=field[6];
            return (int)pwtab;
        }
        grtab[0]=field[0];
        grtab[1]=field[1];
        grtab[2]=(char *)id;
        grtab[3]=(char *)grlist;
        n=0;
        p=field[3];
        while (*p) {
            if (*p==',') { p++; continue; }
            grlist[n++]=p;
            while (*p && *p!=',') p++;
            if (*p) *p++=0;
        }
        grlist[n]=0;
        return (int)grtab;
    }
    return 0;
}

/* The PCC ABI uses one word for both a pointer and an int. */
dbfind(g,name,id)
int g,id;
char *name;
{
    int *t;
    dbreset(g);
    while ((t=(int *)dbnext(g))!=0) {
        if (name) {
            if (!strcmp(name,t[0])) break;
        } else if (id==(int)t[2]) break;
    }
    dbreset(g);
    return (int)t;
}
getpwent(){return dbnext(0);}
getgrent(){return dbnext(1);}
setpwent(){return dbreset(0);}
setgrent(){return dbreset(1);}
endpwent(){return dbreset(0);}
endgrent(){return dbreset(1);}
getpwuid(id) int id; {return dbfind(0,0,id);}
getgrgid(id) int id; {return dbfind(1,0,id);}
getpwnam(s) char *s; {return dbfind(0,s,-1);}
getgrnam(s) char *s; {return dbfind(1,s,-1);}
getpw(id,buf)
int id;
char *buf;
{
    if (!getpwuid(id)) return 1;
    strcpy(buf,rawline);
    return 0;
}
