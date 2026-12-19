%token NUMBER
%left '+'
%left '*'
%%
line : expr { printf("answer %d\n",$1); } ;
expr : NUMBER | expr '+' expr { $$=$1+$3; }
     | expr '*' expr { $$=$1*$3; } ;
%%
int pos;
yylex(){int c;char *p;p="2+3*4";c=p[pos];pos++;if(c>='0'&&c<='9'){yylval=c-'0';return NUMBER;}return c;}
yyerror(s) char *s; {puts(s);}
main(){return yyparse();}
