/* Le test est explicite et exige que la table des tâches soit vide.
 * Le dernier bloc de swap n'appartient ni à V7 ni aux modules. */
static void diskerr(void) {
    char hex[]="0123456789ABCDEF";
    if(fsStage){text("V7 STAGE ");number(fsStage);emit(10);}
    if(!driveError){text("NO DISK ERROR\n");return;}
    text("BLOCK ");number(errorBlock);text(" STATUS $");
    emit(hex[driveError>>4]);emit(hex[driveError&15]);
    switch(driveError) {
    case 0x2b:text(" WRITE PROTECTED");break;
    case 0x27:text(" I/O ERROR");break;
    case 0x28:text(" NO DEVICE");break;
    case 0xfe:text(" VERIFY FAILED");break;
    }
    if(readOnly)text(" LOCKED RO");
    emit(10);
}
static void diskcheck(void) {
    u16 b=swapStart+SWAPBLOCKS-1,i;
    u8 *old=(u8*)0xb000,*test=(u8*)0xb200,*copy=(u8*)0xb400;
    u8 mismatch;
    if(groupPresent()){text("JOB ACTIVE\n");failed=1;return;}
    if(readOnly||!io(1,b,old))goto bad;
    for(i=0;i<512;i++)test[i]=old[i]^0xa5;
    if(!io(2,b,test))goto bad;
    mismatch=!io(1,b,copy)||memcmp(test,copy,512);
    if(!io(2,b,old)||!io(1,b,copy)||memcmp(old,copy,512)||mismatch) {
        readOnly=1;driveError=0xfe;errorBlock=b;goto bad;
    }
    text("WRITE READ RESTORE OK\n");return;
bad:
    failed=1;diskerr();
}
