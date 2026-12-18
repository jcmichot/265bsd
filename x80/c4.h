/* Adapté de C4 de Robert Swierczek, GPLv2, voir contrib/c4/.
 * Port BSD65 du 15 décembre 2026. Entiers et adresses de 16 bits.
 * Le fragment compilé occupe $7100..$75ff, la pile VM $b800..$bfff. */
#include "lib.h"
#define HEADER ((char*)0x7100)
#define CODESTART ((int*)0x7108)
#define DATASTART ((char*)0x7500)
// tokens and classes (operators last and in precedence order)
enum {
  Num = 128, Fun, Sys, Glo, Loc, Id,
  Char, Else, Enum, If, Int, Return, Sizeof, While,
  Assign, Cond, Lor, Lan, Or, Xor, And, Eq, Ne, Lt, Gt, Le, Ge, Shl, Shr, Add, Sub, Mul, Div, Mod, Inc, Dec, Brak
};

// opcodes
enum { LEA ,IMM ,JMP ,JSR ,BZ  ,BNZ ,ENT ,ADJ ,LEV ,LI  ,LC  ,SI  ,SC  ,PSH ,
       OR  ,XOR ,AND ,EQ  ,NE  ,LT  ,GT  ,LE  ,GE  ,SHL ,SHR ,ADD ,SUB ,MUL ,DIV ,MOD ,
       OPEN,READ,CLOS,PRTF,MALC,FREE,MSET,MCMP,EXIT };

