/* Only ARP uses nextHop. IP and transport checksums still use host. */
u8 *nextHop;
u8 selectHop(void);
#ifdef ROUTE_TABLE
#include "routes.inc"
/* Look up more specific gateways before falling back to the default. */
static u8 routedHop(void){
    u8 *via;
    if(!ipaddr[0]||!memcmp(host,ipaddr,4))return 0;
    via=findRoute(host);
    if(via){nextHop=via;return 1;}
    return selectHop();
}
#define selectHop routedHop
#endif
