/* Adapted from nano.c, move.c and search.c, GNU nano 1.0.9.
 * The system handles a single foreground document. Redraw happens in
 * display() after each command, so the upstream immediate hooks are empty. */
static Position current_x;
#define placewewant current_x
#define xplustabs() current_x
#define previous_width() (start-1-bol(start-1))
#define update_cursor() ((void)0)
#define update_line(row,x) (point=start+current_x)
#define check_statblank() ((void)0)
#define UNSET(flag) (keep=0)
#define MODIFIED dirty
#define TEMP_OPT 0
#define ISSET(flag) (flag)
#define finish(code) return done=1
#define statusbar(s) (status=(s))
#define display_main_list() ((void)0)
#define _(s) s
#define do_enter(p) (insert("\n",1),1)
#define do_char(ch) typechar(ch)
/* Hard wrap typed words at column 72. Avoid splitting long tokens.
 * Replacing the separator in place also preserves the mark and gap. */
static void typechar(char c){
    u8 i,col=0,split=0;
    insert(&c,1);
    if(!valid || end-start>127 || end-start<10)return;
    for(i=0;i<end-start;i++){
        if(line[i]==' ' || line[i]==9)split=i;
        col+=line[i]==9?8-(col&7):1;
        if(col>72){
            if(split){
                put(start+split,10);
                valid=0;redraw=1;
            }
            break;
        }
    }
}
static int do_down(void){
    if(end==length)return 0;
    vertical(1);focus();current_x=point-start;return 1;
}
static void do_up(void){
    if(!start)return;
    /* Ctrl-B from the start of a line supplies the preceding width. */
    end=start-1;start=bol(end);
    if(current_x>end-start)current_x=end-start;
    point=start+current_x;valid=0;
}
static void page_down(void){pageMove(1);}
static void page_up(void){pageMove(0);}
static void do_delete(void){removeText(point,1);}
static void do_backspace(void){if(point)removeText(point-1,1);}
static void do_uncut_text(void){yank();}
static void do_mark(void){
    mark=point;marked=!marked;
    status=marked?"Mark Set":"Mark Unset";
}
static void do_replace(void){replaceAll(1);}
static void do_search(void){search(0,0);}
static int do_yesno(u8 all,u8 ignored,const char *question){
    u8 c;
    label(MESSAGE,question,0);
    c=key();
    if(c=='y'||c=='Y')return 1;
    if(c=='n'||c=='N')return 0;
    return -1;
}
/* files.c, WriteOut. Empty response accepts the name in the title.
 * A new path may only create a new V7 file. Retain the old name on failure. */
static char paths[2][48];
static int do_writeout(const char *name,int exiting){
    char *answer=name==paths[0]?paths[1]:paths[0];
    u8 n=prompt("Write (Enter=same)",answer);
    if(n==MISS)return 0;
    if(n)BOX->name=(u16)answer;
    else if(!*name){status="Name required";return 0;}
    dirty=1;mode=1;
    save();
    if(dirty)BOX->name=(u16)name;
    return !dirty;
}
/* search.c do_gotoline, replacing filestruct traversal with offsets. */
static int do_gotoline(long unused){
    Position n=0,p=0;
    u8 i=0,c;
    if(prompt("Line ($=end)",replacement)==MISS)return 0;
    if(replacement[0]=='$'){point=length;return 1;}
    while((c=replacement[i++])!=0){
        if(c<'0' || c>'9' || n>26214){status="Bad line";return 0;}
        n=n*10+c-'0';
    }
    if(!n)return 0;
    while(--n && p<length){p=eol(p);if(p<length)p++;}
    top=point=p;redraw=1;return 1;
}
#define number replacement
static void do_cursorpos(void){
    Position n=point;
    static const Position divisor[]={100000,10000,1000,100,10,1};
    u8 i=0;
    number[0]='#';number[1]=' ';
    for(;i<6;i++){
        char digit='0';
        while(n>=divisor[i]){n-=divisor[i];digit++;}
        number[i+2]=digit;
    }
    i=0;
    status=number+i;
}
#include "upstream.inc"
static u8 command(u8 c){
    current_x=point-start;
    if(c!=11)keep=0;
    switch(c){
#include "keys.inc"
    case 127:do_backspace();break;
    case 10:do_enter_void();break;
    case 27:
        c=key();
        if(c=='g')do_gotoline_void();
        else if(c=='r')do_replace();
        else if(c=='a')do_mark();
        else if(c=='<')point=0;
        else if(c=='>')point=length;
        else if(c=='w')search(0,1);
        break;
    default:if(c>=32 && c<127)do_char(c);else status="Unknown command";
    }
    return !done;
}
