/* Run the original Readline word routines through the bank linker. */
#include "io.h"
int rl_point,rl_end,_rl_allow_pathname_alphabetic_chars;
char *rl_line_buffer="apple orange";
extern int move_word(int,int);
extern int callback_word(int,int);
int entry(void){
    rl_point=0;
    rl_end=strlen(rl_line_buffer);
    if(move_word(1,0)||rl_point!=5)error("forward");
    if(move_word(1,0)||rl_point!=12)error("next");
    if(move_word(-1,0)||rl_point!=6)error("nested");
    if(callback_word(-1,0)||rl_point!=0)error("callback");
    puts65("GNU Readline bank calls OK");
    flush();
    return 0;
}
