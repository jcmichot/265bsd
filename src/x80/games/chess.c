/* Classical chess for 265BSD. The PDP-11 move generator cannot run on
 * the 65C02. Use a padded board and the V7 center weights instead. */
#include "game.h"
typedef signed char Piece;
enum { EMPTY, PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, EDGE=9 };
typedef struct {
    Piece board[120];
    u8 rights,pass;
} Position;
static Position current,trial;
static const Piece dirs[]={1,-1,10,-10,11,-11,9,-9};
static const Piece jump[]={21,-21,19,-19,12,-12,8,-8};
static const Piece row[]={4,2,3,5,6,3,2,4};
static const int value[]={0,100,310,320,500,900,10000};
static const char symbols[]="kqrbnp.PNBRQK";
static const u8 center[]={
    2,3,4,4,4,4,3,2,
    3,6,8,8,8,8,6,3,
    4,8,12,12,12,12,8,4,
    4,8,12,14,14,12,8,4,
    4,8,12,14,14,12,8,4,
    4,8,12,12,12,12,8,4,
    3,6,8,8,8,8,6,3,
    2,3,4,4,4,4,3,2
};
static u8 from,to,bestFrom,bestTo,promotion;
static int best,side;
static u8 rankOf(u8 sq){return sq/10-1;}
static void showSquare(u8 sq){
    putchar('a'+sq%10-1);putchar('0'+rankOf(sq));
}
static void display(void){
    u8 r,f;
    for(r=9;r>=2;r--){
        putchar('0'+r-1);
        for(f=1;f<=8;f++){
            putchar(' ');putchar(symbols[6+current.board[r*10+f]]);
        }
        putchar(10);
    }
    puts80("  a b c d e f g h");
}
static u8 attacked(Piece *b,u8 sq,int who){
    u8 i,t;
    int p;
    if(b[sq-who*10-1]==who||b[sq-who*10+1]==who)return 1;
    for(i=0;i<8;i++){
        if(b[sq+jump[i]]==who*KNIGHT)return 1;
        t=sq+dirs[i];
        if(b[t]==who*KING)return 1;
        while(!b[t])t+=dirs[i];
        p=b[t]*who;
        if(p==QUEEN||p==(i<4?ROOK:BISHOP))return 1;
    }
    return 0;
}
static u8 check(Piece *b){
    u8 k;
    for(k=21;k<=98;k++)if(b[k]==side*KING)return attacked(b,k,-side);
    return 1;
}
static u8 rightsMask(u8 sq){
    switch(sq){
    case 21:return 1;case 25:return 3;case 28:return 2;
    case 91:return 4;case 95:return 12;case 98:return 8;
    }
    return 0;
}
/* Evaluate moves on a separate board. Keep the best legal reply. */
static void consider(u8 dest){
    Piece *b=trial.board;
    int p=current.board[from]*side,score;
    u8 rook;
    if(current.board[dest]==EDGE||current.board[dest]*side>0)return;
    if(side==1&&to&&to!=dest)return;
    memcpy(&trial,&current,sizeof(Position));
    score=value[abs(b[dest])];
    if(p==PAWN){
        if(dest==trial.pass)b[dest-side*10]=0;
        if(rankOf(dest)==1||rankOf(dest)==8){
            p=promotion;score+=value[p]-100;
        }
    }
    if(p==KING&&abs(dest-from)==2){
        rook=dest>from?from+3:from-4;
        b[(dest+from)/2]=b[rook];
        b[rook]=0;
    }
    b[dest]=side*p;b[from]=0;
    trial.pass=p==PAWN&&abs(dest-from)==20?(dest+from)/2:0;
    trial.rights&=~(rightsMask(from)|rightsMask(dest));
    if(check(b))return;
    if(side<0){
        if(attacked(b,dest,1))score-=value[p];
        score+=center[(rankOf(dest)-1)*8+dest%10-1]+rand()%4;
    }
    if(score>best){
        best=score;bestFrom=from;bestTo=dest;
    }
}
static void generate(void){
    Piece *b=current.board;
    u8 i,t,p,base,bit;
    int step;
    if(b[from]==EDGE||b[from]*side<=0)return;
    p=b[from]*side;
    if(p==PAWN){
        step=side*10;
        t=from+step;
        if(!b[t]){
            consider(t);
            if(rankOf(from)==(side>0?2:7)&&!b[t+step])consider(t+step);
        }
        for(i=t-1;i<=t+1;i+=2)
            if(i==current.pass||(b[i]!=EDGE&&b[i]*side<0))consider(i);
        return;
    }
    if(p==KING){
        base=side>0?21:91;
        bit=side>0?1:4;
        if(from==base+4&&!check(b)){
            if((current.rights&bit)&&!b[from-1]&&!b[from-2]&&!b[from-3]
               &&!attacked(b,from-1,-side))consider(from-2);
            if((current.rights&(bit<<1))&&!b[from+1]&&!b[from+2]
               &&!attacked(b,from+1,-side))consider(from+2);
        }
    }
    for(i=0;i<8;i++){
        if((p==BISHOP&&i<4)||(p==ROOK&&i>=4))continue;
        step=p==KNIGHT?jump[i]:dirs[i];
        t=from;
        do{
            t+=step;
            if(b[t]==EDGE)break;
            consider(t);
        }while(!b[t]&&p!=KNIGHT&&p!=KING);
    }
}
static u8 moves(void){
    best=-30000;
    for(from=21;from<=98;from++){
        generate();
        if(side>0&&best>-30000)return 1;
    }
    return best>-30000;
}
static u8 square(char *s){
    if(s[0]<'a'||s[0]>'h'||s[1]<'1'||s[1]>'8')return 0;
    return 21+s[0]-'a'+10*(s[1]-'1');
}
static void gameMain(int argc,char **argv){
    u8 i;
    char input[12];
    memset(current.board,EDGE,120);
    for(i=21;i<=98;i++)if(i%10&&i%10!=9)current.board[i]=0;
    for(i=0;i<8;i++){
        current.board[21+i]=row[i];current.board[31+i]=PAWN;
        current.board[91+i]=-row[i];current.board[81+i]=-PAWN;
    }
    current.rights=15;
    for(;;){
        display();
        side=1;promotion=QUEEN;to=0;
        if(check(current.board))puts80("Check");
        /* For the existence test, allow any destination. */
        if(!moves())break;
        for(;;){
            outs("White (e2e4 or q): ");answer(input,sizeof(input));
            if(*input=='q')return;
            if(strlen(input)<4)continue;
            from=square(input);to=square(input+2);
            if(!from||!to)continue;
            promotion=input[4]=='n'?KNIGHT:input[4]=='b'?BISHOP:input[4]=='r'?ROOK:QUEEN;
            best=-30000;generate();
            if(best>-30000)break;
            puts80("Illegal move");
        }
        current=trial;
        side=-1;promotion=QUEEN;
        if(!moves())break;
        from=bestFrom;to=bestTo;consider(to);
        current=trial;
        outs("Black: ");showSquare(from);showSquare(to);putchar(10);
    }
    puts80(check(current.board)?"Checkmate":"Stalemate");
}
