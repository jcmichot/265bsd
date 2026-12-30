%%
[0-9]+   { yylval=atoi(yytext); return NUMBER; }
[a-z]+   { yylval=1; return NAME; }
[ \t\n] ;
"+" return '+';
"-" return '-';
"*" return '*';
"/" return '/';
"%" return '%';
"(" return '(';
")" return ')';
. return yytext[0];
%%
