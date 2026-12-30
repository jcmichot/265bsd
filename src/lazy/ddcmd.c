/* Adapted from UNIX V7 usr/src/cmd, see contrib/v7 and LICENSE-Caldera.txt. */
#include "v7input.h"
#define	LCASE	01
#define	UCASE	02
#define	SWAB	04
#define NERR	010
#define SYNC	020
int	cflag;

u32 skip;
u32 seekn;
u32 count;
int	files	= 1;
char	*string;
char	*ifile;
char	*ofile;
#ifdef JOB_INODE
static char ibuf[1024];
static char obuf[512];
#else
static char ibuf[2048];
static char obuf[2048];
#endif

int	ibs	= 512;
int	obs	= 512;
int	bs;
int	cbs;
int	ibc;
int	obc;
int	cbc;
u32 nifr;
u32 nipr;
u32 nofr;
u32 nopr;
u32 ntrunc;

u16 obf;
char	*op;
int	nspace;
char	etoa[] = {
	0000,0001,0002,0003,0234,0011,0206,0177,
	0227,0215,0216,0013,0014,0015,0016,0017,
	0020,0021,0022,0023,0235,0205,0010,0207,
	0030,0031,0222,0217,0034,0035,0036,0037,
	0200,0201,0202,0203,0204,0012,0027,0033,
	0210,0211,0212,0213,0214,0005,0006,0007,
	0220,0221,0026,0223,0224,0225,0226,0004,
	0230,0231,0232,0233,0024,0025,0236,0032,
	0040,0240,0241,0242,0243,0244,0245,0246,
	0247,0250,0133,0056,0074,0050,0053,0041,
	0046,0251,0252,0253,0254,0255,0256,0257,
	0260,0261,0135,0044,0052,0051,0073,0136,
	0055,0057,0262,0263,0264,0265,0266,0267,
	0270,0271,0174,0054,0045,0137,0076,0077,
	0272,0273,0274,0275,0276,0277,0300,0301,
	0302,0140,0072,0043,0100,0047,0075,0042,
	0303,0141,0142,0143,0144,0145,0146,0147,
	0150,0151,0304,0305,0306,0307,0310,0311,
	0312,0152,0153,0154,0155,0156,0157,0160,
	0161,0162,0313,0314,0315,0316,0317,0320,
	0321,0176,0163,0164,0165,0166,0167,0170,
	0171,0172,0322,0323,0324,0325,0326,0327,
	0330,0331,0332,0333,0334,0335,0336,0337,
	0340,0341,0342,0343,0344,0345,0346,0347,
	0173,0101,0102,0103,0104,0105,0106,0107,
	0110,0111,0350,0351,0352,0353,0354,0355,
	0175,0112,0113,0114,0115,0116,0117,0120,
	0121,0122,0356,0357,0360,0361,0362,0363,
	0134,0237,0123,0124,0125,0126,0127,0130,
	0131,0132,0364,0365,0366,0367,0370,0371,
	0060,0061,0062,0063,0064,0065,0066,0067,
	0070,0071,0372,0373,0374,0375,0376,0377,
};
char	atoe[] = {
	0000,0001,0002,0003,0067,0055,0056,0057,
	0026,0005,0045,0013,0014,0015,0016,0017,
	0020,0021,0022,0023,0074,0075,0062,0046,
	0030,0031,0077,0047,0034,0035,0036,0037,
	0100,0117,0177,0173,0133,0154,0120,0175,
	0115,0135,0134,0116,0153,0140,0113,0141,
	0360,0361,0362,0363,0364,0365,0366,0367,
	0370,0371,0172,0136,0114,0176,0156,0157,
	0174,0301,0302,0303,0304,0305,0306,0307,
	0310,0311,0321,0322,0323,0324,0325,0326,
	0327,0330,0331,0342,0343,0344,0345,0346,
	0347,0350,0351,0112,0340,0132,0137,0155,
	0171,0201,0202,0203,0204,0205,0206,0207,
	0210,0211,0221,0222,0223,0224,0225,0226,
	0227,0230,0231,0242,0243,0244,0245,0246,
	0247,0250,0251,0300,0152,0320,0241,0007,
	0040,0041,0042,0043,0044,0025,0006,0027,
	0050,0051,0052,0053,0054,0011,0012,0033,
	0060,0061,0032,0063,0064,0065,0066,0010,
	0070,0071,0072,0073,0004,0024,0076,0341,
	0101,0102,0103,0104,0105,0106,0107,0110,
	0111,0121,0122,0123,0124,0125,0126,0127,
	0130,0131,0142,0143,0144,0145,0146,0147,
	0150,0151,0160,0161,0162,0163,0164,0165,
	0166,0167,0170,0200,0212,0213,0214,0215,
	0216,0217,0220,0232,0233,0234,0235,0236,
	0237,0240,0252,0253,0254,0255,0256,0257,
	0260,0261,0262,0263,0264,0265,0266,0267,
	0270,0271,0272,0273,0274,0275,0276,0277,
	0312,0313,0314,0315,0316,0317,0332,0333,
	0334,0335,0336,0337,0352,0353,0354,0355,
	0356,0357,0372,0373,0374,0375,0376,0377,
};
char	atoibm[] =
{
	0000,0001,0002,0003,0067,0055,0056,0057,
	0026,0005,0045,0013,0014,0015,0016,0017,
	0020,0021,0022,0023,0074,0075,0062,0046,
	0030,0031,0077,0047,0034,0035,0036,0037,
	0100,0132,0177,0173,0133,0154,0120,0175,
	0115,0135,0134,0116,0153,0140,0113,0141,
	0360,0361,0362,0363,0364,0365,0366,0367,
	0370,0371,0172,0136,0114,0176,0156,0157,
	0174,0301,0302,0303,0304,0305,0306,0307,
	0310,0311,0321,0322,0323,0324,0325,0326,
	0327,0330,0331,0342,0343,0344,0345,0346,
	0347,0350,0351,0255,0340,0275,0137,0155,
	0171,0201,0202,0203,0204,0205,0206,0207,
	0210,0211,0221,0222,0223,0224,0225,0226,
	0227,0230,0231,0242,0243,0244,0245,0246,
	0247,0250,0251,0300,0117,0320,0241,0007,
	0040,0041,0042,0043,0044,0025,0006,0027,
	0050,0051,0052,0053,0054,0011,0012,0033,
	0060,0061,0032,0063,0064,0065,0066,0010,
	0070,0071,0072,0073,0004,0024,0076,0341,
	0101,0102,0103,0104,0105,0106,0107,0110,
	0111,0121,0122,0123,0124,0125,0126,0127,
	0130,0131,0142,0143,0144,0145,0146,0147,
	0150,0151,0160,0161,0162,0163,0164,0165,
	0166,0167,0170,0200,0212,0213,0214,0215,
	0216,0217,0220,0232,0233,0234,0235,0236,
	0237,0240,0252,0253,0254,0255,0256,0257,
	0260,0261,0262,0263,0264,0265,0266,0267,
	0270,0271,0272,0273,0274,0275,0276,0277,
	0312,0313,0314,0315,0316,0317,0332,0333,
	0334,0335,0336,0337,0352,0353,0354,0355,
	0356,0357,0372,0373,0374,0375,0376,0377,
};



static u8 bad,keep,ioError;
static u32 outPosition;
#include "progress.inc"
#ifdef JOB_INODE
#define JOB 3
#include "job.inc"
#endif

/* Print diagnostics on the console, outside the data stream. */
static void diagnostic(const char *message){
    u8 *saved=*os->capture;
    u16 dest=*os->destination;
    *os->capture=0;
    *os->destination=0;
    if(showing){putchar(10);showing=0;}
    if(message)puts80(message);
    else{
        dec80(nifr,1);putchar('+');dec80(nipr,1);puts80(" records in");
        dec80(nofr,1);putchar('+');dec80(nopr,1);puts80(" records out");
        if(ntrunc){dec80(ntrunc,1);puts80(" truncated records");}
    }
    *os->destination=dest;
    *os->capture=saved;
}

static int ddMatch(const char *s){
    u16 n=strlen(s);
    if(strncmp(string,s,n))return 0;
    string+=n;
    return 1;
}

/* V7 suffixes and products. Check before multiplying on a 16-bit CPU. */
static u32 ddNumber(u32 maximum){
    u32 value=0,m;
    if(*string<'0'||*string>'9')bad=1;
    while(*string>='0'&&*string<='9'){
        m=*string++-'0';
        if(value>(maximum-m)/10){bad=1;return 0;}
        value=value*10+m;
    }
    while(*string){
        switch(*string++){
        case 'm':case 'M':m=1048576UL;break;
        case 'k':m=1024;break;
        case 'w':m=2;break;
        case 'b':m=512;break;
        case '*':case 'x':m=ddNumber(maximum);break;
        default:bad=1;return 0;
        }
        if(m && value>maximum/m){bad=1;return 0;}
        value*=m;
    }
    return value;
}

static void flsh(void){
    int i;
    if(!obc || ioError)return;
    if(obf){
        if(vol->write(obf,outPosition,obuf,obc)!=obc)ioError=1;
        outPosition+=obc;
    }else if(!discard)for(i=0;i<obc;i++)putchar(obuf[i]);
    if(!ioError){
        transferred+=obc;
        report(0);
        if(obc==obs)nofr++;
        else nopr++;
    }
    obc=0;
}

static void null(int);

static void cnull(int cc)
{
	int c;

	c = cc;
	if(cflag&UCASE && c>='a' && c<='z')
		c += 'A'-'a';
	if(cflag&LCASE && c>='A' && c<='Z')
		c += 'a'-'A';
	null(c);
}

static void null(int c)
{

	*op = c;
	op++;
	if(++obc >= obs) {
		flsh();
		op = obuf;
	}
}

static void ascii(int cc)
{
	int c;

	c = etoa[cc] & 0377;
	if(cbs == 0) {
		cnull(c);
		return;
	}
	if(c == ' ') {
		nspace++;
		goto out;
	}
	while(nspace > 0) {
		null(' ');
		nspace--;
	}
	cnull(c);

out:
	if(++cbc >= cbs) {
		null('\n');
		cbc = 0;
		nspace = 0;
	}
}

static void ebcdic(int cc)
{
	int c;

	c = cc;
	if(cflag&UCASE && c>='a' && c<='z')
		c += 'A'-'a';
	if(cflag&LCASE && c>='A' && c<='Z')
		c += 'a'-'A';
	c = atoe[c] & 0377;
	if(cbs == 0) {
		null(c);
		return;
	}
	if(cc == '\n') {
		while(cbc < cbs) {
			null(atoe[' ']);
			cbc++;
		}
		cbc = 0;
		return;
	}
	if(cbc == cbs)
		ntrunc++;
	cbc++;
	if(cbc <= cbs)
		null(c);
}

static void ibm(int cc)
{
	int c;

	c = cc;
	if(cflag&UCASE && c>='a' && c<='z')
		c += 'A'-'a';
	if(cflag&LCASE && c>='A' && c<='Z')
		c += 'a'-'A';
	c = atoibm[c] & 0377;
	if(cbs == 0) {
		null(c);
		return;
	}
	if(cc == '\n') {
		while(cbc < cbs) {
			null(atoibm[' ']);
			cbc++;
		}
		cbc = 0;
		return;
	}
	if(cbc == cbs)
		ntrunc++;
	cbc++;
	if(cbc <= cbs)
		null(c);
}

/* A logical record may exceed all available RAM. Count it once,
 * even when a short final record ends at a buffer boundary. */
static int streamRecords(void){
    u32 left;
    u16 want,i;
    while(position<limit && (!count || nifr<count)){
#ifdef JOB_INODE
        left=job.left?job.left:recordSize;
        job.left=0;
#else
        left=recordSize;
#endif
        while(left && position<limit){
            os->yieldCPU();
#ifdef JOB_INODE
            if(REG(0xc000)&128){
                job.output=outPosition;job.done=transferred;
                job.records=nifr;job.left=left;job.record=recordSize;
                job.outino=obf;job.progress=progress;job.start=started;
                if(pauseJob(ifile,ofile))return 0;
                job.left=0;
            }
#endif
            if(REG(0xc000)==0x83){REG(0xc010)=0;if(progress)report(1);return 130;}
            want=left>sizeof ibuf?sizeof ibuf:(u16)left;
            if(limit-position<want)want=(u16)(limit-position);
            if(readInput(ibuf,want)!=want){
                diagnostic("dd: read error");return 1;
            }
            if(obf){
                if(vol->write(obf,outPosition,ibuf,want)!=want){
                    diagnostic("dd: write error");return 1;
                }
                outPosition+=want;
            }else if(!discard){
                for(i=0;i<want;i++)putchar(ibuf[i]);
            }
            left-=want;
            transferred+=want;
            if(position<limit && (left || !count || nifr+1<count))report(0);
        }
        if(left){nipr++;nopr++;}
        else{nifr++;nofr++;}
    }
    report(1);
    return 0;
}

int program(int argc,char **argv){
    void (*conv)(int);
    char *ip;
    int a,c;
    u8 errors=0;
#ifdef JOB_INODE
    int state=loadJob();
    if(state==1)return 0;
    if(state==2){
        ifile=job.name;ofile=*job.dest?job.dest:0;
        if(!openInput(ifile)||limit!=job.size||(source<16384 && source!=job.input)){
            diagnostic("dd: input changed");return 1;
        }
        discard=(ofile!=0)&&!strcmp(ofile,"/dev/null");
        if(job.outino && (!(obf=vol->find(ofile))||obf!=job.outino||vol->size(obf)<job.output)){
            diagnostic("dd: output changed");return 1;
        }
        position=job.offset;outPosition=job.output;transferred=job.done;
        nifr=nofr=job.records;recordSize=job.record;count=job.limitRecords;
        progress=job.progress;irqClock=RTC->active;hz=irqClock?1024:1;
        started=job.start;previous=ticks();
        return streamRecords();
    }
#endif
	conv = null;
	for(c=1; c<argc; c++) {
		string = argv[c];
        if(!strcmp(string,"status=progress")){progress=1;continue;}
		if(ddMatch("ibs=")) {
			ibs = ddNumber(2048);
			continue;
		}
		if(ddMatch("obs=")) {
			obs = ddNumber(2048);
			continue;
		}
		if(ddMatch("cbs=")) {
			cbs = ddNumber(2048);
			continue;
		}
		if (ddMatch("bs=")) {
			recordSize=ddNumber(0x7fffffffUL);
            bs=recordSize>sizeof ibuf ? sizeof ibuf : (int)recordSize;
            if(!bs)bad=1;
			continue;
		}
		if(ddMatch("if=")) {
			ifile = string;
			continue;
		}
		if(ddMatch("of=")) {
			ofile = string;
			continue;
		}
		if(ddMatch("skip=")) {
			skip = ddNumber(0xffffffUL);
			continue;
		}
		if(ddMatch("seek=")) {
			seekn = ddNumber(0xffffffUL);
			continue;
		}
		if(ddMatch("count=")) {
			count = ddNumber(0xffffffffUL);
			continue;
		}
		if(ddMatch("files=")) {
			files = ddNumber(2048);
			continue;
		}
		if(ddMatch("conv=")) {
		cloop:
			if(ddMatch(","))
				goto cloop;
			if(*string == '\0')
				continue;
			if(ddMatch("notrunc")){keep=1;goto cloop;}
			if(ddMatch("ebcdic")) {
				conv = ebcdic;
				goto cloop;
			}
			if(ddMatch("ibm")) {
				conv = ibm;
				goto cloop;
			}
			if(ddMatch("ascii")) {
				conv = ascii;
				goto cloop;
			}
			if(ddMatch("lcase")) {
				cflag |= LCASE;
				goto cloop;
			}
			if(ddMatch("ucase")) {
				cflag |= UCASE;
				goto cloop;
			}
			if(ddMatch("swab")) {
				cflag |= SWAB;
				goto cloop;
			}
			if(ddMatch("noerror")) {
				cflag |= NERR;
				goto cloop;
			}
			if(ddMatch("sync")) {
				cflag |= SYNC;
				goto cloop;
			}
		}

        diagnostic("dd: bad argument");return 2;
    }
    if(bs)ibs=obs=bs;
#ifdef JOB_INODE
    if((ibs!=obs || conv!=null || cflag) && (ibs>sizeof ibuf || obs>sizeof obuf || recordSize>sizeof obuf)){
        os->command="/lib/ddconv";os->monitor->m->refresh=7;return 0;
    }
#endif
    if(bad || !ibs || !obs || files!=1 || (!ofile && seekn) ||
       (recordSize>sizeof ibuf && (conv!=null || cflag)) ||
       skip>0xffffffffUL/(bs?recordSize:ibs) ||
       seekn>0xffffffUL/(bs?recordSize:obs)){
        diagnostic("dd: invalid size, offset or files");return 2;
    }
    if(conv==null && (cflag&(LCASE|UCASE)))conv=cnull;
    if(!openInput(ifile)){diagnostic("dd: cannot open input");return 1;}
    position=skip*(bs?recordSize:ibs);
    outPosition=seekn*(bs?recordSize:obs);
    discard=(ofile!=0) && !strcmp(ofile,"/dev/null");
    if(ofile && !discard){
        obf=vol->find(ofile);
        if(obf){
            if(obf==source || (vol->mode(obf)&0170000)!=REGULAR ||
               (!keep && !seekn && !vol->truncate(obf))){
                diagnostic("dd: unsafe or invalid output");return 1;
            }
        }else obf=vol->create(ofile,0);
        if(!obf){diagnostic("dd: cannot create output");return 1;}
    }
    if(progress){
        irqClock=RTC->active;
        hz=irqClock?1024:1;
        started=previous=ticks();
    }
#ifdef JOB_INODE
    if(ibs==obs && conv==null && !cflag){
        if(!bs)recordSize=ibs;
        job.limitRecords=count;
        return streamRecords();
    }
#else
    if(bs && conv==null && !cflag)return streamRecords();
#endif
    op=obuf;
    while(!ioError && position<limit && (!count || nifr+nipr<count)){
        u32 start=position;
        if(!((nifr+nipr)&7))os->yieldCPU();
        if(REG(0xc000)==0x83){REG(0xc010)=0;if(progress)report(1);return 130;}
#ifdef __llvm__
        /* bs= with no conversion is one record per V7 transfer.
         * Bypass the staging page only for a regular file. */
        if(bs && ibs<=512 && conv==null && source && !isDisk(source) && !available){
            ibc=limit-position>ibs?ibs:(int)(limit-position);
            if(vol->read(source,position,ibuf,ibc)!=ibc)ibc=-1;
            else position+=ibc;
        }else
#endif
        ibc=readInput(ibuf,ibs);
        if(ibc<0){
            errors=1;
            diagnostic("dd: read error");
            if(!(cflag&NERR))break;
            position=start+ibs;
            available=0;
            ibc=0;
        }
        if(ibc!=ibs){
            nipr++;
            if(cflag&SYNC){
                memset(ibuf+ibc,0,ibs-ibc);
                ibc=ibs;
            }
        }else nifr++;
        ip=ibuf;
        if(cflag&SWAB){
            for(c=ibc/2;c;c--){
                a=*ip++;
                ip[-1]=*ip;
                *ip++=a;
            }
        }
#ifdef __llvm__
        /* Preserve short-record accounting and swab/sync processing. */
        if(bs && conv==null && obf){
            if(ibc){
                if(vol->write(obf,outPosition,ibuf,ibc)!=ibc)ioError=1;
                else if(ibc==obs)nofr++;
                else nopr++;
                outPosition+=ibc;
            }
            continue;
        }
#endif
        for(c=0;c<ibc && !ioError;c++)(*conv)(ibuf[c]&0377);
        if(bs && conv==null){flsh();op=obuf;}
    }
    flsh();
    if(ioError)diagnostic("dd: write error");
    report(1);
    return ioError || errors;
}
