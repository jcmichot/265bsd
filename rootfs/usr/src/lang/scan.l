DIGIT [0-9]
%%
{DIGIT}+    { printf("num %s\n",yytext); }
[a-z]+      { printf("word %s\n",yytext); }
[ \t\n]+   ;
%%
main(){yylex();return 0;}
