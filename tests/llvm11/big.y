%token NUMBER NAME
%left '+' '-'
%left '*' '/' '%'
%%
line : expr { printf("answer %d\n",$1); } ;
expr : NUMBER | NAME
     | expr '+' expr { $$=$1+$3; }
     | expr '-' expr { $$=$1-$3; }
     | expr '*' expr { $$=$1*$3; }
     | expr '/' expr { $$=$1/$3; }
     | expr '%' expr { $$=$1%$3; }
     | '(' expr ')' { $$=$2; } ;
%%
#include "lex.yy.c"
yyerror(s) char *s; {return 1;}
main(){return yyparse();}
