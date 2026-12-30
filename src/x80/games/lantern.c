/* Lantern. Retrieve three survey markers and reach the upper exit
 * before the lamp runs out. Climbing costs more than walking. */
#include "game.h"
static void gameMain(int argc,char **argv){
    u8 room=0,fuel=28,found=0,i,j,markers[20],dest,cost;
    char cmd[12];
    memset(markers,0,sizeof(markers));
    for(i=1;i<=3;i++){
        j=5*i+rand()%5;
        markers[j]=1;
    }
    puts80("LANTERN   Find three markers. Return to the entrance at A.");
    puts80("Use n s e w or q. Going north costs two units.");
    for(;;){
        if(markers[room]){markers[room]=0;found++;puts80("Survey marker recovered!");}
        if(!room&&found==3){puts80("Survey complete!");return;}
        if(!fuel){puts80("Your lamp went out.");return;}
        for(i=0;i<20;i++){
            putchar(i==room?'@':markers[i]?'*':i?'.':'A');
            putchar(i%5==4?10:' ');
        }
        say("Light %d  Markers %d/3 > ",(int)fuel,(int)found);
        answer(cmd,sizeof(cmd));dest=room;cost=1;
        switch(*cmd){
        case 'q':return;
        case 'n':if(room>=5)dest-=5;cost=2;break;
        case 's':if(room<15)dest+=5;break;
        case 'e':if(room%5<4)dest++;break;
        case 'w':if(room%5)dest--;break;
        }
        if(room!=dest&&cost<=fuel){room=dest;fuel-=cost;}
        else if(cost>fuel){puts80("Not enough light.");return;}
    }
}
