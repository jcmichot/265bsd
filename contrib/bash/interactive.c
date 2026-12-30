/* GNU Bash 2.05b console adapter, GPL v2 or later.
 * The resident loop is the only code allowed to replace a bank. */
#include <string.h>
#include <stdlib.h>
typedef unsigned char byte;
byte __fastcall__ mpmap(byte);
byte rawkey(void),recall(void),nextjob(void);
void accept(void),submit(void),expandtab(void),display(void),redraw(void),accepted(void);
#define AT(a) (*(volatile byte*)(a))
#define rl_line_buffer ((char*)0x9b00)
#define cursor AT(0x9ba0)
#define depth AT(0x9ba1)
#define jobid AT(0x9ba2)
#define jobpid AT(0x9bb0)
#define state AT(0x9bb1)
#define command ((char*)0x9bb2)
#define draft ((char*)0x9c00)
#define undo ((char*)0x9ca0)
#define cut ((char*)0x9d40)
static int rl_point,rl_end;
static byte undoPoint,draftPoint,valid;
static void syncLine(void){
    rl_end=strlen(rl_line_buffer);
    rl_point=rl_end;
}
static void snapshot(void){
    strcpy(undo,rl_line_buffer);
    undoPoint=rl_point;
    valid=1;
}
#pragma code-name ("MP0")
#include "../out/rl205.inc"
static void edit(byte c){
    int a=rl_point,b=a;
    char s[2];
    if(c==1){rl_beg_of_line();return;}
    if(c==5){rl_end_of_line();return;}
    if(c==2||c==8){if(a)rl_point--;return;}
    if(c==6||c==21){if(a<rl_end)rl_point++;return;}
    if(c==31){
        if(valid){strcpy(rl_line_buffer,undo);syncLine();rl_point=undoPoint;valid=0;}
        return;
    }
    if(c==20&&a&&rl_end>1){
        snapshot();
        if(a==rl_end)a--;
        c=rl_line_buffer[a];rl_line_buffer[a]=rl_line_buffer[a-1];
        rl_line_buffer[a-1]=c;rl_point=a+1;return;
    }
    if(c==25){snapshot();rl_insert_text(cut);return;}
    if(c==4){if(b<rl_end)b++;}
    else if(c==127){if(a)a--;}
    else if(c==23){
        while(a&&rl_line_buffer[a-1]==' ')a--;
        while(a&&rl_line_buffer[a-1]!=' ')a--;
    }else if(c==24)a=0;
    else if(c==11||c==15)b=rl_end;
    else if(c>=32&&c<127){
        snapshot();s[0]=c;s[1]=0;rl_insert_text(s);return;
    }
    if(a==b)return;
    snapshot();
    if(c!=4&&c!=127){memcpy(cut,rl_line_buffer+a,b-a);cut[b-a]=0;}
    rl_delete_text(a,b);rl_point=a;
}
#pragma code-name ("MP1")
static void navigate(byte c){
    if(c==9){snapshot();expandtab();syncLine();rl_point=cursor;return;}
    if(c==12){redraw();return;}
    if(c==16||c==11){
        if(!depth){strcpy(draft,rl_line_buffer);draftPoint=rl_point;}
        depth++;
        if(!recall()){depth--;return;}
    }else if(depth){
        depth--;
        if(depth)recall();
        else strcpy(rl_line_buffer,draft);
    }
    syncLine();if(!depth)rl_point=draftPoint;
}
#define NO_JOB (-1)
#define DUP_JOB (-2)
#define JM_SUBSTRING 1
#define DIGIT(c) ((c)>='0'&&(c)<='9')
#define job_slots 64
static int current_job,previous_job;
static int all_digits(char *s){
    if(!*s)return 0;
    while(*s){if(!DIGIT(*s))return 0;s++;}
    return 1;
}
/* Iterate group leaders through the kernel instead of a linked process list. */
static int get_job_by_name(char *name,int flags){
    int found=NO_JOB;
    jobid=0;
    while(nextjob()){
        if(flags?strstr(command,name)!=0:!strncmp(command,name,strlen(name))){
            if(found!=NO_JOB)return DUP_JOB;
            found=jobid-1;
        }
    }
    return found;
}
#include "../out/spec205.inc"
#define jobs ((byte*)0x9bc0)
#define JSTOPPED 3
#define JRUNNING 1
#define JOBSTATE(i) jobs[i]
static byte job_state(int i){return jobs[i];}
#define STOPPED(i) (job_state(i)==JSTOPPED)
#define RUNNING(i) (job_state(i)==JRUNNING)
#include "../out/jobs205.inc"
static int resolve(char *s){
    previous_job=current_job=NO_JOB;
    jobid=0;
    memset(jobs,0,job_slots);
    while(nextjob())jobs[jobid-1]=state;
    reset_current();
    return get_job_spec(s);
}
#undef jobs
#pragma code-name ("MP2")
static void showJobs(byte mode){
    char num[6];
    jobid=0;
    while(nextjob()){
        *rl_line_buffer=0;
        if(mode!='p'){
            strcpy(rl_line_buffer,"[");utoa(jobid,num,10);strcat(rl_line_buffer,num);
            strcat(rl_line_buffer,jobid-1==current_job?"]+ ":jobid-1==previous_job?"]- ":"]  ");
        }
        if(mode){utoa(jobpid,num,10);strcat(rl_line_buffer,num);}
        if(mode!='p'){
            strcat(rl_line_buffer,state==3?" Stopped  ":" Running  ");
            strcat(rl_line_buffer,command);
        }
        strcat(rl_line_buffer,"\n");display();
    }
    *rl_line_buffer=0;
}
static void rewrite(int id){
    jobid=id;
    if(id<0||id>=64||nextjob()!=id+1){
        strcpy(rl_line_buffer,id==DUP_JOB?"bash: ambiguous job spec\n":"bash: no such job\n");
        display();strcpy(rl_line_buffer,"false");return;
    }
    if(*draft=='%')strcpy(draft,"fg ");
    else if(!strchr(draft,' '))strcat(draft," ");
    /* kill takes a negative process group. fg/bg/wait take a live PID. */
    if(!strncmp(draft,"kill ",5)){
        if(draft[5]=='%')strcpy(draft,"kill -TERM ");
        strcpy(strrchr(draft,' ')+1,"-");
        utoa(AT(0x9bbf),draft+strlen(draft),10);
    }else utoa(jobpid,strrchr(draft,' ')+1,10);
    strcpy(rl_line_buffer,draft);
}
#pragma code-name ("MP3")
static int rl_backward_word(int count,int key);
static int rl_alphabetic(int c){
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||DIGIT(c);
}
#include "../out/word205.inc"
/* Use the history service without overwriting the pre-search draft. */
static byte searchHistory(void){
    char *query=(char*)0x9bb0;
    byte n=0,c,limit=depth;
    query[0]=0;
    snapshot();
    for(;;){
        cursor=rl_point;
        c=rawkey();
        if(c==7||c==27){
            strcpy(rl_line_buffer,undo);syncLine();rl_point=undoPoint;
            depth=limit;
            return 0;
        }
        if(c==13||c==3)return c;
        if(c==18)depth++;
        else if(c==127){if(n)n--;depth=1;}
        else if(c>=32&&c<127&&n<63){query[n++]=c;depth=1;}
        else return c;
        query[n]=0;
        while(depth<=24&&recall()){
            if(strstr(rl_line_buffer,query))break;
            depth++;
        }
        if(depth>24||!recall()){
            depth=limit;strcpy(rl_line_buffer,undo);
        }
        syncLine();
    }
}
static void meta(byte c){
    int a=rl_point;
    if(c==27)c=rawkey();else c&=127;
    if(c=='b')rl_backward_word(1,c);
    else if(c=='f')rl_forward_word(1,c);
    else if(c=='d'){
        snapshot();rl_forward_word(1,c);
        memcpy(cut,rl_line_buffer+a,rl_point-a);cut[rl_point-a]=0;
        memmove(rl_line_buffer+a,rl_line_buffer+rl_point,rl_end-rl_point+1);
        syncLine();rl_point=a;
    }
}

#pragma code-name ("CODE")
static void jobs(void){
    char *s=rl_line_buffer;
    int id;
    if(!strcmp(s,"jobs")||!strcmp(s,"jobs -l")||!strcmp(s,"jobs -p")){
        mpmap(1);resolve("");mpmap(2);showJobs(s[4]?s[6]:0);return;
    }
    if(*s!='%'&&strcmp(s,"fg")&&strcmp(s,"bg")&&strncmp(s,"fg %",4)&&
       strncmp(s,"bg %",4)&&strncmp(s,"wait %",6)&&strncmp(s,"kill %",6)&&
       !(strstr(s," %")&&!strncmp(s,"kill -",6)))return;
    if(strlen(s)>149)return;
    strcpy(draft,s);s=strchr(draft,'%');
    mpmap(1);id=resolve(s?s:"");mpmap(2);rewrite(id);
}
byte entry(void){
    byte c,bank=255,want;
    if(AT(0x9ba3)!=0x52)return 126;
    rl_point=rl_end=valid=depth=0;
    *cut=*rl_line_buffer=0;
    for(;;){
        cursor=rl_point;c=rawkey();
        if(c==18||c==27||c>=128){
            if(bank!=3){mpmap(3);bank=3;}
            if(c!=18){meta(c);continue;}
            c=searchHistory();
            if(!c)continue;
        }
        if(c==3||c==13||(c==4&&!rl_end))break;
        want=c==9||c==12||c==16||c==14||c==10||(c==11&&rl_point==rl_end);
        if(want!=bank){mpmap(want);bank=want;}
        if(want)navigate(c);else edit(c);
    }
    if(c==3){strcpy(rl_line_buffer,"^C\n");display();*rl_line_buffer=0;submit();return 0;}
    if(c==4){strcpy(rl_line_buffer,"\n");display();strcpy(rl_line_buffer,"exit");submit();return 0;}
    accept();accepted();jobs();submit();return 0;
}
