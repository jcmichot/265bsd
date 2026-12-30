/* V7 quiz.c. Keep the recursive category and answer grammar. */
#include "game.h"
#include "lines.h"
static int disj(int s);
static int string(int s);
static int eat(int s,char c);
static int fold(char c);
static void pub1(int s);
char *eu;
char *ev;
static int cmp(char *u,char *v)
{
	int x;
	eu = u;
	ev = v;
	x = disj(1);
	if(x!=1)
		return(x);
	return(eat(1,0));
}

static int disj(int s)
{
	int t, x;
	char *u;
	u = eu;
	t = 0;
	for(;;) {
		x = string(s);
		if(x>1)
			return(x);
		switch(*ev) {
		case 0:
		case ']':
		case '}':
			return(t|x&s);
		case '|':
			ev++;
			t |= s;
			s = 0;
			continue;
		}
		if(s) eu = u;
		if(string(0)>1)
			return(2);
		switch(*ev) {
		case 0:
		case ']':
			return(0);
		case '}':
			return(1);
		case '|':
			ev++;
			continue;
		default:
			return(2);
		}
	}
}

static int string(int s)
{
	int x;
	for(;;) {
		switch(*ev) {
		case 0:
		case '|':
		case ']':
		case '}':
			return(1);
		case '\\':
			ev++;
			if(*ev==0)
				return(2);
			if(*ev=='\n') {
				ev++;
				continue;
			}
		default:
			if(eat(s,*ev)==1)
				continue;
			return(0);
		case '[':
			ev++;
			x = disj(s);
			if(*ev!=']' || x>1)
				return(2);
			ev++;
			if(s==0)
				continue;
			if(x==0)
				return(0);
			continue;
		case '{':
			ev++;
			x = disj(s);
			if(*ev!='}'||x>1)
				return(2);
			ev++;
			continue;
		}
	}
}

static int eat(int s,char c)
{
	if(*ev!=c)
		return(2);
	if(s==0) {
		ev++;
		return(1);
	}
	if(fold(*eu)!=fold(c))
		return(0);
	eu++;
	ev++;
	return(1);
}

static int fold(char c)
{
	if(c<'A'||c>'Z')
		return(c);
	return(c|040);
}

static void publish(char *t)
{
	ev = t;
	pub1(1);
}

static void pub1(int s)
{
	for(;;ev++){
		switch(*ev) {
		case '|':
			s = 0;
			continue;
		case ']':
		case '}':
		case 0:
			return;
		case '[':
		case '{':
			ev++;
			pub1(s);
			continue;
		case '\\':
			if(*++ev=='\n')
				continue;
		default:
			if(s)
				putchar(*ev);
		}
	}
}

static char record[512],response[128],*field[10];
static u16 offsets[300];
static u8 segment(void){
    char *s=record;
    u8 n=1;
    field[0]=s;
    while(*s){
        if(*s=='\\'&&s[1]){s+=2;continue;}
        if(*s==':'&&n<10){*s=0;field[n++]=s+1;}
        s++;
    }
    return n;
}
static u8 facts(void){
    u16 n=0;
    while(readLine(record+n,sizeof(record)-n)){
        n=strlen(record);
        if(!n||record[n-1]!='\\')return 1;
        n--;
    }
    return n!=0;
}
static void gameMain(int argc,char **argv){
    u8 i,a=0,b=0,n,train=0,miss;
    u16 k,count=0,correct=0,wrong=0;
    char *index="/usr/games/quiz.k/index";
    while(argc>1){
        if(!strcmp(argv[1],"-t"))train=1;
        else if(!strcmp(argv[1],"-i")&&argc>2){index=argv[2];argc--;argv++;}
        else break;
        argc--;argv++;
    }
    openData(index);
    while(facts()){
        n=segment();
        a=b=0;
        for(i=1;i<n;i++){
            if(argc<3){publish(field[i]);putchar(' ');}
            else{
                if(cmp(argv[1],field[i])==1)a=i;
                if(cmp(argv[2],field[i])==1)b=i;
            }
        }
        if(argc<3)putchar(10);
        if(a&&b)break;
    }
    if(argc<3)return;
    if(!a||!b){puts80("Unknown subjects");return;}
    a--;b--;
    openData(field[0]);
    while(count<300){
        offsets[count]=offset-avail+at;
        if(!facts())break;
        count++;
    }
    while(count){
        k=rand()%count;
        seekTo(offsets[k]);
        if(!facts())break;
        n=segment();miss=0;
        if(a<n&&b<n&&*field[a]&&*field[b]){
            publish(field[a]);putchar(10);
            for(;;){
                answer(response,sizeof(response));
                if(!strcmp(response,":q"))goto end;
                if(!*response){publish(field[b]);putchar(10);miss=1;break;}
                if(cmp(response,field[b])==1){puts80("Right!");break;}
                puts80("What?");miss=1;
            }
            if(miss)wrong++;else correct++;
        }
        if(!train||!miss)offsets[k]=offsets[--count];
    }
end:
    say("Right %d  Wrong %d\n",correct,wrong);
}
