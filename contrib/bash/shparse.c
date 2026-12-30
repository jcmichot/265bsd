/*
 * UNIX shell — S. R. Bourne, Bell Telephone Laboratories.
 * Port partiel V7 pour 65C02. Adaptations de word.c, cmd.c, string.c,
 * xec.c. Copyright(C) Caldera International Inc. 2001-2002.
 * All rights reserved. Conditions dans LICENSE-Caldera.txt.
 *
 * Les pointeurs d'arbre V7 deviennent des indices sur 8 bits. Les chaînes
 * et l'arbre résident hors de l'overlay pendant l'exécution des programmes.
 */
/* V7 grammar lives in a private A_CALL overlay. */
#include "../x80/abi.h"
#define BG 14
#define ALT 15
#define ENDARM 16
#define RP 17
#define LP 18


#define NWORDS 96
#define NNODES 48
#define COMMAND 1
#define TAND 2
#define TORF 3
#define TLST 4
#define TFIL 5
#define TIF 6
#define TFOR 7
#define TWH 8
#define TUN 9
#define SEMI 10
#define IN 11
#define OUT 12
#define APP 13
#define TOK typ[at]
#define ARG words[at]

static u8 at,nodes,depth,err,*typ;
static Tree *tree;
static char **words;
static u8 cmd(void);
static u8 is(const char *s) { return TOK==COMMAND && !strcmp(ARG,s); }
static u8 stop(void) {
    return is("}")||TOK==RP||TOK==ENDARM||is("esac")||is("elif")||is("then")||is("else")||is("fi")||is("do")||is("done");
}
static void expect(const char *s) {
    if(is(s)) at++;
    else err=1;
}
static u8 makelist(u8 type,u8 l,u8 r) {
    Tree *t;
    if(nodes>=NNODES-1) {err=1;return 0;}
    t=&tree[++nodes];
    t->type=type;t->left=l;t->right=r;t->other=0;
    return nodes;
}
static u8 item(void) {
    u8 i=at,t,b;
    if(err||!TOK||(stop()&&!is("elif"))) return 0;
    if(is("{")) {
        at++;t=cmd();expect("}");return t;
    }
    if(TOK==LP) {
        at++;t=makelist(LP,0,0);
        tree[t].left=cmd();
        if(TOK==RP)at++;else err=1;
        return t;
    }
    if(is("case")) {
        u8 arm,last=0;
        at++;
        if(TOK!=COMMAND){err=1;return 0;}
        t=makelist(ALT,at,0);at++;expect("in");
        while(!err) {
            while(TOK==SEMI)at++;
            if(is("esac")){at++;break;}
            if(TOK!=COMMAND){err=1;return 0;}
            arm=makelist(ALT,at,0);at++;
            while(TOK==TFIL){
                at++;if(TOK!=COMMAND){err=1;return 0;}
                at++;
            }
            if(TOK!=RP){err=1;return 0;}
            at++;
            if(last)tree[last].other=arm;else tree[t].right=arm;
            last=arm;tree[arm].right=cmd();
            if(TOK==ENDARM)at++;else if(!is("esac"))err=1;
        }
        return t;
    }
    if(is("if")||is("elif")) {
        at++;t=makelist(TIF,0,0);
        tree[t].left=cmd();expect("then");
        tree[t].right=cmd();
        if(is("elif")) {if(++depth>6){err=1;return 0;}tree[t].other=item();depth--;return t;}
        if(is("else")) {at++;tree[t].other=cmd();}
        expect("fi");
        return t;
    }
    if(is("for")) {
        at++;t=makelist(TFOR,at,0);
        if(TOK!=COMMAND) {err=1;return 0;}
        at++;
        if(is("in")){at++;while(TOK==COMMAND)at++;}
        else if(TOK!=SEMI)err=1;
        tree[t].other=at;
        while(TOK==SEMI) at++;
        expect("do");tree[t].right=cmd();expect("done");return t;
    }
    if(is("while")||is("until")) {
        b=is("until")?TUN:TWH;at++;
        t=makelist(b,0,0);
        tree[t].left=cmd();expect("do");
        tree[t].right=cmd();expect("done");return t;
    }
    while(TOK==COMMAND||(TOK>=IN&&TOK<=APP)) at++;
    if(at==i) {err=1;return 0;}
    return makelist(COMMAND,i,at);
}
static u8 term(void) {
    u8 t=item(),r;
    while(!err && TOK==TFIL) {
        at++;r=item();
        if(!r) err=1;
        t=makelist(TFIL,t,r);
    }
    return t;
}
static u8 list(void) {
    u8 r=term(),b,t;
    while(!err && r && (TOK==TAND||TOK==TORF)) {
        b=TOK;at++;t=term();
        if(!t) err=1;
        r=makelist(b,r,t);
    }
    return r;
}
static u8 cmd(void) {
    u8 t=0,next;
    if(++depth>6) {err=1;return 0;}
    while(TOK==SEMI) at++;
    while(!err && TOK && !stop()) {
        next=list();
        if(TOK==BG) {
            if(tree[next].type!=COMMAND){err=1;return 0;}
            tree[next].other=1;TOK=SEMI;
        }
        t=t?makelist(TLST,t,next):next;
        if(TOK!=SEMI) break;
        while(TOK==SEMI) at++;
    }
    depth--;
    return t;
}

u8 entry(Xapi *api){
    BashFrame *frame=api->shell;
    if(!frame->parsing)return 1;
    tree=frame->tree;
    words=frame->words;
    typ=frame->types;
    frame->root=cmd();
    frame->count=at;
    frame->error=err;
    return 0;
}
