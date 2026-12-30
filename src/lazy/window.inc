    id=band-6;
    if (U16(0x68dd)!=U16(0x664c)) {
        /* Directory tags are independent of file offsets. */
        for (band=0;band<16;band++)
            if (REG(0x68e0+band)>=42) REG(0x68e0+band)=0;
        U16(0x68dd)=U16(0x664c);
    }
