%%
[0-9]   { yylval=yytext[0]-'0'; return NUMBER; }
[ \t\n] ;
.       return yytext[0];
%%
