static void edit(char *arg,u8 action) {
    char *val=arg;
    while(*val && *val!=' ') val++;
    if(*val) *val++=0;
    if(!*arg || strlen(strrchr(arg,'/')?strrchr(arg,'/')+1:arg)>14) {
        text("BAD NAME\n");failed=1;return;
    }
    if(proTarget(arg)){
        if(!proSave(arg,val,action==2,0)){failed=1;text("ProDOS: WRITE ERROR\n");}
        return;
    }
    strcat(val,"\n");
    if(!storefile(arg,val,strlen(val),action==2)) {failed=1;text("WRITE ERROR\n");}
    else text("SAVED\n");
}
