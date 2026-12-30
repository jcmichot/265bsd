/* Adapted from V7 hangman. Seek to a random record, then find a word
 * that fits the board. Bound the scan even for a custom dictionary. */
#include "game.h"
#include "lines.h"
static char realword[64],word[26],alphabet[27];
static u8 chooseWord(void){
    u8 pass,n;
    seekTo(((u16)rand()*2u)%limit);
    readLine(realword,sizeof(realword));
    for(pass=0;pass<2;pass++){
        while(readLine(realword,sizeof(realword))){
            n=strlen(realword);
            if(n>=7&&n<sizeof(word)&&strspn(realword,"abcdefghijklmnopqrstuvwxyz")==n){
                memset(word,'.',n);word[n]=0;return 1;
            }
        }
        seekTo(0);
    }
    return 0;
}
static void gameMain(int argc,char **argv){
    u8 i,n,miss,hit;
    char input[16],c;
    openData(argc>1?argv[1]:"/usr/games/lib/words");
    while(limit&&chooseWord()){
        n=miss=0;alphabet[0]=0;
        while(miss<7&&strchr(word,'.')){
            say("guesses: %s word: %s errors: %d/7\nguess: ",alphabet,word,(int)miss);
            answer(input,sizeof(input));c=input[0];
            if(c<'a'||c>'z'||strchr(alphabet,c))continue;
            alphabet[n++]=c;alphabet[n]=0;
            hit=0;
            for(i=0;realword[i];i++)if(realword[i]==c){word[i]=c;hit=1;}
            if(!hit)miss++;
        }
        say(miss==7?"the answer was %s\n":"you win, the word is %s\n",realword);
    }
    puts80("No suitable words");
}
