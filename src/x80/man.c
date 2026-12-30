/* Le lecteur de more respecte la pagination et les redirections du shell. */
#define program displayPages
#include "more.c"
#undef program

int program(int argc, char **argv){
    char path[32], *args[2], *topic;
    if(argc==3 && !strcmp(argv[1],"1"))topic=argv[2];
    else if(argc==2)topic=argv[1];
    else if(argc==1)topic="index";
    else {puts80("usage: man [1] command | man -k");return 2;}
    if(!strcmp(topic,"-k"))topic="index";
    if(!strncmp(topic,"/bin/",5))topic+=5;
    if(!strncmp(topic,"/usr/bin/",9))topic+=9;
    if(!strncmp(topic,"/usr/local/bin/",15))topic+=15;
    if(!*topic||strlen(topic)>12||strchr(topic,'/'))goto missing;
    strcpy(path,"/usr/man/man1/");
    strcat(path,topic);
    strcat(path,".1");
    if(!vol->find(path))goto missing;
    args[0]="more";
    args[1]=path;
    return displayPages(2,args);
missing:
    outs("man: no manual entry for ");puts80(topic);return 1;
}
