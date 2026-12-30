/* Sequential records with bounded storage and support for random seeks. */
static u16 source,limit,offset,at,avail;
static char block[512];
static void seekTo(u16 pos){
    offset=pos;
    at=avail=0;
}
static void openData(const char *path){
    source=vol->find(path);
    if(!source||vol->size(source)>65535UL){
        puts80("Missing or oversized game data");
        quit();
    }
    limit=vol->size(source);
    seekTo(0);
}
static u8 readLine(char *s,u16 cap){
    u16 n=0;
    char c;
    for(;;){
        if(at==avail){
            if(offset==limit){s[n]=0;return n!=0;}
            avail=limit-offset;
            if(avail>512)avail=512;
            if(vol->read(source,offset,block,avail)!=avail){
                puts80("Game data read failed");quit();
            }
            offset+=avail;
            at=0;
        }
        c=block[at++];
        if(c==10){s[n]=0;return 1;}
        if(n+1<cap)s[n++]=c;
    }
}
