// Fixed 0.27.39 kernel. Count inclusive auxblock cycles up to its RTS.
// The X80 entries are timestamps, including the shell and preceding overlays.
function observe(p,pc,now){
    if(pc===0x8000 || pc===0x7000){
        const id=pc===0x8000?'entry8000':'entry7000';
        if(!p[id])p[id]=now-p.begin;
    }
    if(pc===0x51e7){
        p.auxCalls=(p.auxCalls||0)+1;
        p.auxStart=now;
        p.auxReturn=wordAt(0x101+cpu.sp)+1;
        p.auxSp=(cpu.sp+2)&255;
    }else if(pc===p.auxReturn && cpu.sp===p.auxSp){
        p.auxCycles=(p.auxCycles||0)+now-p.auxStart;
        p.auxReturn=null;
    }
}
