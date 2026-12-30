static char *entry(u8 index,u8 save){
    char *s=HBUF+(index%3)*160;
    u8 page=0x50+2*(index/3);
    auxblock(1,0,page,HBUF);
    if(save){
        strcpy(s,line);
        auxblock(2,0,page,HBUF);
    }
    s[155]=0;return s;
}
static char *previous(u8 back){
    return entry((histNext+24-back)%24,0);
}
static void back(u8 n){
    if(!serial)pos-=n;
    if(serial)while(n--)serput(8);
}
static void remember(void){
    u8 i;
    if(!strcmp(line,"history")){
        for(i=histCount;i;i--){number(histCount-i+1);text("  ");text(previous(i));emit(10);}
        *line=0;
    }else if(!strcmp(line,"history -c")){
        histNext=histCount=0;*line=0;
    }else if(*line&&(!histCount||strcmp(line,previous(1)))){
        entry(histNext,1);
        histNext=(histNext+1)%24;
        if(histCount<24)histCount++;
    }
}
