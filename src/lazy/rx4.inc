/* Only the control socket is used here. Consume the known remainder
 * before sampling Sn_RX_RSR again. A new overlay can inherit a live
 * socket, so always read the first cursor from the chip. */
static u16 rxLeft, rxPtr;
static u16 recvbuf(void *data,u16 cap) {
    u16 n;
    if(!rxLeft){
        rxLeft=stable(CTRL+38);
        if(!rxLeft)return 0;
        rxPtr=word(CTRL+40);
    }
    n=rxLeft<cap?rxLeft:cap;
    rxBurst(0x6000+(rxPtr&2047),data,n);
    rxPtr+=n;
    rxLeft-=n;
    putword(CTRL+40,rxPtr);
    if(!op(CTRL,64)){rxLeft=0;return 0;}
    return n;
}
