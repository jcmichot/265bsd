#include "../abi.h"
#include <stdlib.h>
#include <setjmp.h>
/*
 * sed -- stream  editor
 *
 *
 */

#include "../re/ops.h"
#define NLINES	48
#define	DEPTH	20
#define PTRSIZE	48
#define RESIZE	1800
#define	ABUFSIZE	20
#define	LBSIZE	1024
#define	ESIZE	256
#define	LABSIZE	24
#define NBRA	9

#define ACOM	01
#define BCOM	020
#define CCOM	02
#define	CDCOM	025
#define	CNCOM	022
#define COCOM	017
#define	CPCOM	023
#define DCOM	03
#define ECOM	015
#define EQCOM	013
#define FCOM	016
#define GCOM	027
#define CGCOM	030
#define HCOM	031
#define CHCOM	032
#define ICOM	04
#define LCOM	05
#define NCOM	012
#define PCOM	010
#define QCOM	011
#define RCOM	06
#define SCOM	07
#define TCOM	021
#define WCOM	014
#define	CWCOM	024
#define	YCOM	026
#define XCOM	033


/* One record layout for both V7 union views. On branch instructions
 * re1 is unused, so the 65C02 port keeps a separate typed link. */
typedef struct reptr {
    char *ad1,*ad2,*re1,*rhs;
    struct reptr *lb1;
    u16 fcode;
    u8 command,gfl,pfl,inar,negfl;
} Rep;

#pragma bss-name(push,"SHARED")
static Xapi *os;
static Rep ptrspace[PTRSIZE];
static char respace[RESIZE]; /* Referenced indirectly by sed1 through Rep pointers. */
static u32 tlno[NLINES];
static char *files[42];
static u8 nflag,fileCount;
#pragma bss-name(pop)

#define vol (*os->volume)
static char linebuf[LBSIZE+1];
static jmp_buf errors;
static char bittab[]={1,2,4,8,16,32,64,128};
static void die(const char *msg){
    os->print("sed: ");os->print(msg);os->put(10);longjmp(errors,1);
}
