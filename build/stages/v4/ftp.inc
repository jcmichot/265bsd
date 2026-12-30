        /* Assemble three sectors even across short W5100 deliveries.
         * Flush a short tail only on CLOSE_WAIT with no RX bytes left. */
        n=recvbuf(DATA,PACKET+held,1536-held);
        if(n) {
            held+=n;
            t=POLLS;
            if(held<1536)continue;
        } else {
            if(rd(DATA+3)!=28 || stable(DATA+38))continue;
            if(!held)return 1;
        }
        n=held;
        held=0;
