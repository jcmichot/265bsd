/* Research Unix V7 cal.c. Preserve the British September 1752 transition. */
#include "io.h"
#define PROGRAM_NAME "cal"
#include "argv.h"
static int jan1(int y);
static void cal(int m,int y,char *p,int w);
static int integer(char *s){
    int n=0;
    while(*s){
        if(*s<'0'||*s>'9'||n>999)return 0;
        n=n*10+*s++-'0';
    }
    return n;
}
static void pstr(char *s,int n){
    while(n && !s[n-1])n--;
    while(n--){emit(*s?*s:' ');s++;}
    emit(10);
}
char dayw[] =
	" S  M Tu  W Th  F  S";
char	*smon[]= {
	"January", "February", "March", "April",
	"May", "June", "July", "August",
	"September", "October", "November", "December",
};
char	string[432];
char	mon[] = {
	0,
	31, 29, 31, 30,
	31, 30, 31, 31,
	30, 31, 30, 31,
};

static void cal(int m,int y,char *p,int w)
{
	int d,i;
	register char *s;

	s = p;
	d = jan1(y);
	mon[2] = 29;
	mon[9] = 30;

	switch((jan1(y+1)+7-d)%7) {

	/*
	 *	non-leap year
	 */
	case 1:
		mon[2] = 28;
		break;

	/*
	 *	1752
	 */
	default:
		mon[9] = 19;
		break;

	/*
	 *	leap year
	 */
	case 2:
		;
	}
	for(i=1; i<m; i++)
		d += mon[i];
	d %= 7;
	s += 3*d;
	for(i=1; i<=mon[m]; i++) {
		if(i==3 && mon[m]==19) {
			i += 11;
			mon[m] += 11;
		}
		if(i > 9)
			*s = i/10+'0';
		s++;
		*s++ = i%10+'0';
		s++;
		if(++d == 7) {
			d = 0;
			s = p+w;
			p = s;
		}
	}
}

/*
 *	return day of the week
 *	of jan 1 of given year
 */

static int jan1(int yr)
{
	int y,d;

/*
 *	normal gregorian calendar
 *	one extra day per four years
 */

	y = yr;
	d = 4+y+(y+3)/4;

/*
 *	julian calendar
 *	regular gregorian
 *	less three days per 400
 */

	if(y > 1800) {
		d -= (y-1701)/100;
		d += (y-1601)/400;
	}

/*
 *	great calendar changeover instant
 */

	if(y > 1752)
		d += 3;

	return(d%7);
}
static int program(int argc,char **argv){
    int y,m,i,j;
    if(argc<2||argc>3)error("usage: cal [month] year");
    y=integer(argv[argc-1]);
    if(!y)error("Bad argument");
    if(argc==3){
        m=integer(argv[1]);if(!m||m>12)error("Bad argument");
        text(smon[m-1]);emit(' ');number(y);emit(10);puts65(dayw);
        cal(m,y,string,24);
        for(i=0;i<144;i+=24)pstr(string+i,24);
    }else{
        number(y);emit(10);
        for(i=0;i<12;i+=3){
            memset(string,0,sizeof(string));
            for(j=0;j<3;j++){
                memcpy(string+23*j,smon[i+j],3);
            }
            pstr(string,72);
            memset(string,0,sizeof(string));
            for(j=0;j<3;j++){
                text(dayw);text("   ");cal(i+j+1,y,string+23*j,72);
            }
            emit(10);
            for(j=0;j<432;j+=72)pstr(string+j,72);
        }
    }
    return 0;
}
