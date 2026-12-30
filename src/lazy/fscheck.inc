    if(repair){
        /* Repair reconnects unlinked inodes on the root filesystem.
         * The internal RAM disk has its own block space. Other mounts
         * can mask a directory or have active references to the root. */
        if(os->ids[*os->suDepth].uid){
            puts80("fsck: -y requires root");return 1;
        }
        if(readOnly){
            puts80("fsck: root filesystem is read-only");return 1;
        }
        if(groupPresent() || REG(0x503f)){
            puts80("fsck: finish active or stopped jobs first");return 1;
        }
        if(*os->destination){
            puts80("fsck: -y requires console output");return 1;
        }
        for(slot=0;slot<MCOUNT;slot++){
            if(!MROOT[slot])continue;
            if(MROOT[slot]==12 && MKIND[slot]==3 && MDRIVE[slot]==127)continue;
            puts80("fsck: unmount secondary volumes before -y");return 1;
        }
    }
    /* Keep a repair pass atomic with respect to the X80 stop hook. */
    if(repair)REG(0x197a)=0;
    puts80(repair?"fsck: checking / (repair)":"fsck: checking / (read-only)");
