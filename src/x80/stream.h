/* State common to the application and the packet overlay. A small
 * receive window bounds the space needed for a piggybacked reply. */
#define CTRL 0
#define DATA 1
#define OPEN4 1
#define SEND4 2
#define READ4 3
#define CLOSE4 4
#define LISTEN4 5
#define ACCEPT4 6
typedef struct {
    u8 state,ip[4],mac[6];
    u16 src,dst;
    u32 tx,rx;
    u16 pos,end;
    u8 bytes[512],fin;
} Stream;
extern Stream streams[];
extern u8 remoteIP[4];
extern u16 serialPort;
u16 packet(u8 op,u8 id,void *buf,u16 n);
u16 operate(u8 op,u8 id,void *buf,u16 n);
