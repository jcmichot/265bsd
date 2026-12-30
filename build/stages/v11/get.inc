/* Control and data phases are serialized. Reuse the reply area only after
 * the FTP control reply has been consumed or the HTTP GET acknowledged. */
#define DATA_BUF ((u8*)0xa800)
#define LINE ((char*)0xa800)
static u8 command(char *verb,char *arg) {
    strcpy(LINE,verb);
    strcat(LINE,arg);
    strcat(LINE,"\r\n");
    return sendData((u8*)LINE,strlen(LINE));
}
static u8 reply(char digit){
    u16 n=0,r;
    do{
        r=take((u8*)LINE+n,2047-n);
        if(!r)return 0;
        n+=r;
    }while(n<4||LINE[n-1]!=10);
    LINE[n]=0;
    return LINE[0]==digit && LINE[3]==' ';
}
static u8 download(u8 http){
    u16 n,used=0,batch=4096;
    char *start,*len,*end;
    u32 expected=0;
    u8 headers=http;
    u8 *data=DATA_BUF;
    while(!ended){
        n=take(data+used,6143-used-(data-DATA_BUF));
        if(broken)return 0;
        used+=n;
        if(headers){
            DATA_BUF[used]=0;
            start=strstr((char*)DATA_BUF,"\r\n\r\n");
            if(!start){if(used>2048)return 0;continue;}
            if(strncmp((char*)DATA_BUF,"HTTP/1.",7)||strncmp((char*)DATA_BUF+8," 200 ",5))return 0;
            len=strstr((char*)DATA_BUF,"\r\nContent-Length: ");
            if(!len||len>=start)return 0;
            expected=strtoul(len+18,&end,10);
            if(*end!=13)return 0;
            start+=4;
            used-=start-(char*)DATA_BUF;
            /* Keep the first body fragment in place until the first flush. */
            data=(u8*)start;
            if(data-DATA_BUF>512){memmove(DATA_BUF,data,used);data=DATA_BUF;}
            headers=0;
        }
        /* V7 reserves up to ten blocks per append. Retain the old
         * threshold while headers still occupy part of the window.
         * The advertised TCP window is 1024 bytes. */
        if(data==DATA_BUF)batch=5120;
        if(used>=batch){
            if(!chunk(data,batch))return 0;
            used-=batch;
            if(used)frameCopy(DATA_BUF,data+batch,used);
            data=DATA_BUF;
        }
    }
    return !headers&&chunk(data,used)&&(!http||position==expected);
}
static u8 upload(void){
    u32 length=vol->size(dest);
    u16 n;
    while(position<length){
        n=vol->read(dest,position,DATA_BUF,1024);
        if(!n||n>1024||!sendData(DATA_BUF,n)||!retryPacket()||
           longword(payload+8)!=seq||payload[13]!=16)return 0;
        outstanding=0;
        position+=n;
    }
    return 1;
}
static u8 transfer(char **args){
    u32 cmdSeq,cmdAck,dataSeq,dataAck,portNumber;
    char *p,*end;
    u8 sending=!strcmp(args[2],"put"),ok;
    if(!strcmp(args[2],"http")){
        if(!dial(80))return 0;
        strcpy(LINE,"GET /");strcat(LINE,args[3]);
        strcat(LINE," HTTP/1.0\r\nConnection: close\r\n\r\n");
        return sendData((u8*)LINE,strlen(LINE))&&download(1);
    }
    if(!sending&&strcmp(args[2],"ftp"))return 0;
    if(!dial(21)||!reply('2')||!command("USER ","anonymous")||!reply('3')||
       !command("PASS ","apple@local")||!reply('2')||
       !command("TYPE ","I")||!reply('2')||!command("EPSV","")||!reply('2'))return 0;
    p=strstr(LINE,"(|||");
    if(!p)return 0;
    portNumber=strtoul(p+4,&end,10);
    if(!portNumber||portNumber>65535||*end!='|')return 0;
    cmdSeq=seq;cmdAck=ack;
    local++;
    if(!dial((u16)portNumber))return 0;
    dataSeq=seq;dataAck=ack;
    remote=21;local--;seq=cmdSeq;ack=cmdAck;
    if(!command(sending?"STOR ":"RETR ",args[3])||!reply('1'))return 0;
    cmdSeq=seq;cmdAck=ack;
    local++;remote=portNumber;
    seq=dataSeq;ack=dataAck;
    ok=sending?upload():download(0);
    if(!segment(17,0,0)||!ok)return 0;
    remote=21;local--;seq=cmdSeq;ack=cmdAck;ended=0;
    return reply('2');
}
