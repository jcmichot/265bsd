/* A counted V7 table. Prefix length is in bits, addresses in wire order. */
#define ROUTE_FILE "/etc/routes"
#define ROUTE_LIMIT 8
typedef struct {u8 net[4],bits,via[4];} Route4;
static struct {u8 used;Route4 row[ROUTE_LIMIT];} table4;
static u8 readRoutes(void){
    u16 ino=vol->find(ROUTE_FILE);
    table4.used=0;
    if(!ino)return 1;
    return vol->read(ino,0,&table4,sizeof table4)==sizeof table4&&table4.used<=ROUTE_LIMIT;
}
static u8 onLink(u8 *via){
    u8 i;
    if(!via[0]||via[0]>=224||!memcmp(via,os->ip4,4))return 0;
    for(i=0;i<4;i++)if((via[i]^os->ip4[i])&os->ip4[8+i])return 0;
    return 1;
}
static u8 *findRoute(u8 *dst){
    u8 i,j,n,best=0,*hop=0;
    Route4 *r;
    if(!readRoutes())return 0;
    for(i=0;i<table4.used;i++){
        r=&table4.row[i];
        if(r->bits<=best||r->bits>32||!onLink(r->via))continue;
        n=r->bits;
        for(j=0;n;j++){
            if((dst[j]^r->net[j])&(n>=8?255:(255<<(8-n))))break;
            n=n>=8?n-8:0;
        }
        if(!n){best=r->bits;hop=r->via;}
    }
    return hop;
}
