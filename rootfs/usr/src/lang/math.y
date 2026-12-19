%token NUMBER
%left '+'
%left '*'
%%
line : expr { printf("answer %d\n",$1); } ;
expr : NUMBER | expr '+' expr { $$=$1+$3; }
     | expr '*' expr { $$=$1*$3; } ;
%%
#include "lex.yy.c"
yyerror(s) char *s; {return 1;}
main(){return yyparse();}
