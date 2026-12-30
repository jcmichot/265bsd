/* GNU Bash 1.14.7, parse.y (FSF 1989), y.tab.c Bison 1.25.
 * Adaptation BSD65, décembre 2026. Licence dans contrib/bash-1.14.7.
 * Même automate et numérotation des productions. Les actions produisent
 * directement des indices dans l'arbre du moteur d'exécution BSD65. */
#include "../x80/abi.h"
#define YYFLAG (-32767-1)
#ifdef BASH205
#include "../out/grammar205.h"
#else
#include "../out/grammar.h"
#define YYLAST 533
#define YYNTBASE 45
#define YYFINAL 258
#endif
#define STACK 100
static BashFrame *b;
static Xapi *api;
static Tree *tree;
static u8 nodes,bad;
static int states[STACK];
static u8 values[STACK],starts[STACK],ends[STACK],tokens[97];
static char **words;
static u8 *types;
static const char *keywords[]={
    "if","then","else","elif","fi","case","esac","for","select",
    "while","until","do","done","function","in","!"
};
/* Traduction des codes du lecteur BSD65 en symboles internes de Bison. */
static const u8 symbols[]={0,19,22,23,0,37,0,0,0,0,34,39,38,24,33,0,28,44,43,0,0,0,35};
static void tokenize(void){
    u8 i,k,t,command=1,clause=0,pattern=0;
    for(i=0;i<b->count;i++){
        t=symbols[types[i]];
        if(t==19){
            if(clause==1||clause==3)clause++;
            else if((clause==2||clause==4)&&!strcmp(words[i],"in")){
                t=17;pattern=clause==4;clause=0;
            }else if(pattern){
                if(!strcmp(words[i],"esac")){t=9;pattern=0;}
            }else if(command||(i>=2&&tokens[i-2]==16)){
                for(k=0;k<16;k++)if(!strcmp(words[i],keywords[k])){t=3+k;break;}
                if(!strcmp(words[i],"{"))t=41;
                if(!strcmp(words[i],"}"))t=42;
                if(t==10||t==11)clause=1;
                if(t==8)clause=3;
                if(t==14)clause=0;
            }
        }
        if(t==28)pattern=1;
        if(t==44)pattern=0;
        command=t==3||t==4||t==5||t==6||t==12||t==13||t==14||t==18||
                t==35||t==22||t==23||t==33||t==34||t==37||t==41||t==43||t==44;
        tokens[i]=t;
    }
    tokens[i]=35;
#ifdef BASH205
    /* Translate the shared lexical vocabulary to 2.05b terminals. */
    {
        static const u8 translate[]={
          0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,20,21,24,25,26,
          30,31,32,33,34,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53
        };
        for(k=0;k<=i;k++)tokens[k]=translate[tokens[k]];
        /* GNU yylex returns one COND_CMD between COND_START and COND_END.
         * Leave the original word indices intact for deferred expansion. */
        for(k=0;k<i;k++){
            if(tokens[k]!=24||strcmp(words[k],"[[")!=0)continue;
            if(k && tokens[k-1]==24)continue;
            if(k+4>=i || types[k+1]!=1 || types[k+2]!=1 || types[k+3]!=1 ||
               types[k+4]!=1 || strcmp(words[k+4],"]]") ||
               (strcmp(words[k+2],"==") && strcmp(words[k+2],"!=") &&
                strcmp(words[k+2],"="))){bad=1;return;}
            tokens[k]=17;tokens[k+1]=29;tokens[k+4]=18;
            k+=4;
        }
    }
#endif
     /* Fin d'unité syntaxique. */
}
static u8 make(u8 kind,u8 l,u8 r,u8 extra){
    Tree *p;
    if(nodes>=47){bad=1;return 0;}
    p=&tree[++nodes];p->type=kind;p->left=l;p->right=r;p->other=extra;
    return nodes;
}
static u8 background_node(u8 n){
    if(tree[n].type!=1)bad=1;
    else tree[n].other=1;
    return n;
}
/* Les arguments de chaque production sont les valeurs de sa partie droite.
 * first et end désignent l'intervalle de tokens [first,end[. */
static u8 action(u8 rule,u8 base,u8 first,u8 end){
    u8 *v=values+base;
    u8 *s=starts+base;
    u8 n;
#ifdef BASH205
    if(rule==90)return make(23,first+1,first+3,*words[first+2]=='!');
    if(bsdAction[rule]==123)return 0; /* for name in ; do ... done */
    if(!bsdAction[rule])return yyr2[rule]?v[0]:0;
    rule=bsdAction[rule];
#endif
    switch(rule){
    case 39: return make(1,first,end,0);
    case 40: tree[v[0]].right=end;return v[0];
    case 44: case 56: case 68: case 70: case 72:bad=1;return 0;
    case 67:return make(21,s[0],s[4]+1,end-1);
    case 69:return make(21,s[1],s[5]+1,end-1);
    case 71:return make(21,s[1],s[3]+1,end-1);
    case 45:case 46:return make(7,s[1],v[4],s[1]+1);
    case 47:case 48:return make(7,s[1],v[5],s[1]+1);
    case 49:case 50:return make(7,s[1],v[8],s[5]);
    case 51:return make(15,s[1],0,0);
    case 52:case 53:return make(15,s[1],v[4],0);
    case 54:case 55:return make(rule==54?8:9,v[1],v[3],0);
    case 73:return make(18,v[1],0,0);
    case 74:case 78:return make(6,v[1],v[3],0);
    case 75:case 79:return make(6,v[1],v[3],v[5]);
    case 76:case 80:return make(6,v[1],v[3],v[4]);
    case 77:case 95:return v[1];
    case 82:case 88:
        n=v[0];while(tree[n].other)n=tree[n].other;
        tree[n].other=v[1];return v[0];
    case 83:case 89:return make(15,s[1],v[3],0);
    case 84:case 90:return make(15,s[1],0,0);
    case 85:case 91:return make(15,s[2],v[4],0);
    case 86:case 92:return make(15,s[2],0,0);
    case 98:case 113:return background_node(v[0]);
    case 100:case 115:return make(2,v[0],v[3],0);
    case 101:case 116:return make(3,v[0],v[3],0);
    case 102:return make(4,background_node(v[0]),v[3],0);
    case 103:case 104:return make(4,v[0],v[3],0);
    case 106:case 120:return make(19,v[1],0,0);
    case 117:return make(4,background_node(v[0]),v[2],0);
    case 118:return make(4,v[0],v[2],0);
    case 121:return make(5,v[0],v[3],0);
    default:return yyr2[rule]?v[0]:0;
    }
}
/* Pilote LALR à pile bornée. Aucun malloc, récupération à la ligne suivante. */
static u8 yyparse(u8 look){
    int state=0,index,next;
    u8 top=0,token,rule,len,base,first,end,val,symbol;
    states[0]=0;
    for(;;){
        if(top>=STACK-2||look>b->count+1)return 1;
        token=look>b->count?0:tokens[look];
        index=yypact[state];
        if(index!=YYFLAG&&(index+=token)>=0&&index<=YYLAST&&yycheck[index]==token){
            next=yytable[index];
            if(next==YYFINAL)return 0;
            if(!next||next==YYFLAG)return 1;
            if(next>0){
                states[++top]=state=next;
                starts[top]=look;
#ifdef BASH205
                if(token==29)look+=2;
#endif
                ends[top]=++look;values[top]=0;
                continue;
            }
            rule=-next;
        }else rule=yydefact[state];
        if(!rule||rule==3)return 1;
        if(rule==1||rule==2){
            b->root=rule==1?values[top-1]:0;
            return 0;
        }
        len=yyr2[rule];
        if(len>top)return 1;
        base=top-len+1;
        first=len?starts[base]:look;
        end=len?ends[top]:look;
        val=action(rule,base,first,end);
        if(bad)return 1;
        top-=len;
        symbol=yyr1[rule]-YYNTBASE;
        index=yypgoto[symbol]+states[top];
        state=index>=0&&index<=YYLAST&&yycheck[index]==states[top]?
              yytable[index]:yydefgoto[symbol];
        states[++top]=state;
        values[top]=val;starts[top]=first;ends[top]=end;
    }
}
#include "expand.inc"
#include "functions.inc"
#include "help.inc"
u8 entry(Xapi *interface){
    char *arg;
    int builtin;
    api=interface;b=api->shell;
    if(!b->parsing){
        arg=api->arguments;
#ifdef BASH205
        if(!strcmp(arg,"-i"))arg+=2;
#endif
        if(!strcmp(arg,"--version")){
            api->print("GNU bash " SHELL_VERSION " - BSD65 partial port\n");return 0;
        }
        if(!strcmp(arg,"--help")){help("");return 0;}
        if(*arg=='-'&&strncmp(arg,"-c ",3)){
            api->print("usage: bash [-c command | script]\n");return 2;
        }
        if(!b->launching){api->print("bash: launch at prompt only\n");return 2;}
        b->mode=*arg?2:1;
        memset(b->aliases,0,sizeof(b->aliases));
        memcpy(b->aliases[0],"l\0ls -la",9);
        memcpy(b->aliases[1],"lf\0ls -FCa",11);
        return 0;
    }
    tree=b->tree;words=b->words;types=b->types;
    b->root=0;
#ifdef BASH205
    if(b->parsing==1){
        u8 i;
        for(i=0;i<b->count;i++){
            if(types[i]==18||
               (types[i]==1&&(strstr(words[i],"$((")||strstr(words[i],"${")||!strcmp(words[i],"[[")))){
                b->parsing=2;
                api->command="/lib/b2lex";
                api->monitor->m->refresh=7;
                return 0;
            }
        }
    }
#endif
    if(b->count&&b->count<=2&&types[0]==1&&!strcmp(words[0],"help")){
        help(b->count==2?words[1]:"");b->error=0;return 0;
    }
    builtin=alias_builtin();
    if(builtin){b->error=builtin<0;return 0;}
    alias_expand();brace_expand();
    if(bad){api->print("bash: expansion limit\n");return 1;}
    tokenize();
#ifdef BASH205
    if(bad){b->error=1;return 0;}
#endif
    b->error=yyparse(0)||link_functions();
    return 0;
}
