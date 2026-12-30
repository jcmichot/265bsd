program files(input,output);
var f:text; n:integer; c:char;
begin
 assign(f,'sample.txt');
 rewrite(f);
 writeln(f,123);
 writeln(f,'A');
 reset(f);
 readln(f,n);
 readln(f,c);
 if eof(f) then writeln('N=',n:5,c:2);
 close(f)
end.
