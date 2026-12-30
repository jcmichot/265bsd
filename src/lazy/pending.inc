    /* A server may acknowledge a cold read asynchronously before the
     * final data becomes available. Do not send the request a second time.
     * Save the async ID and validate the final header against it. */
    {
        u8 pending=0,asyncId[8];
#ifdef READ_CS
        u16 got=0,n;
#else
        if(!sendbuf(CTRL,PACKET,bytes+4))return 0;
#endif
#ifdef READ_CS
        if(!sendData(PACKET,bytes+4))return 0;
#endif
        for(;;){
#ifdef READ_CS
            while(got<4){
                n=take(PACKET+got,CAP+4-got);
                if(!n)return 0;
                got+=n;
            }
#else
            if(!exact(PACKET,4))return 0;
#endif
            length=((u16)PACKET[2]<<8)|PACKET[3];
            if(W(PACKET)||length<66||length>CAP)return 0;
#ifdef READ_CS
            while(got<length+4){
                n=take(PACKET+got,CAP+4-got);
                if(!n)return 0;
                got+=n;
            }
#else
            if(!exact(PDU,length))return 0;
#endif
            if(memcmp(PDU,"\xfeSMB",4)||W(PDU+4)!=64||W(PDU+12)!=commandId||
               !(PDU[16]&1)||(PDU[16]&8)||D(PDU+20)||D(PDU+24)!=mid||D(PDU+28))
                return 0;
            if(commandId>1&&memcmp(PDU+40,session,8))return 0;
            status=D(PDU+8);
            if(pending){
                if(!(PDU[16]&2)||memcmp(PDU+32,asyncId,8)||status==0x103UL)return 0;
                break;
            }
            if(!(PDU[16]&2)){
                if(commandId>3&&memcmp(PDU+36,tree,4))return 0;
                break;
            }
            if(status!=0x103UL)return 0;
            memcpy(asyncId,PDU+32,8);
            pending=1;
#ifdef READ_CS
            got-=length+4;
            memmove(PACKET,PACKET+length+4,got);
#endif
        }
    }
    return ++mid!=0;
}
