            /* The synchronous network gate owns a complete 64 KiB window.
             * A null sink needs the protocol checks, but no disk round trip.
             * Count bytes only after the overlay acknowledges the entire read.
             * A cache hit or an ordinary inode falls through to normal I/O. */
            if(discard && source>=0x4000 && source<0x8000 &&
               !(u16)position && !available && ((u16*)&left)[1] &&
               ((u16*)&limit)[1]>((u16*)&position)[1]){
                REG(0x68b4)=0;
                REG(0x68b3)=0xd3;
                i=vol->read(source,position,ibuf,1);
                REG(0x68b3)=0;
                if(i!=1)goto failedRead;
                if(REG(0x68b4)==0xad){
                    /* A discarded window must never serve a later read. */
                    REG(0x68de)=255;
                    REG(0x68b4)=0;
                    ++((u16*)&position)[1];
                    ++((u16*)&transferred)[1];
                    --((u16*)&left)[1];
                    report(0);
                    continue;
                }
            }
