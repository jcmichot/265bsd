        /* In a READ reply the usual UDP, RPC and NFS headers occupy 136
         * bytes. Protect the end of the first KiB during the second RX.
         * Move unexpected header layouts before restoring those bytes. */
        if(n3Error)return 0;
        if(n && payload!=PACKET+held)memmove(PACKET+held,payload,n);
        if(held)memcpy((u8*)0xb378,(u8*)0xb978,136);
        replyBase=(u8*)0xaf78;
        held+=n;
        if(held!=1024 || eof || left==n || n!=1024) {
            if(held && !chunk(PACKET,held))return 0;
            held=0;
        }
