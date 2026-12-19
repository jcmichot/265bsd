%%
s : 'a' { puts("valid"); } ;
%%
int seen;
yylex(){if(seen)return 0;seen=1;return 97;}
yyerror(s) char *s; {puts(s);}
main(){return yyparse();}
