program numreal(output);
var x:array[1..3000] of real;
procedure incval(var a:double; b:real);
begin a:=a+b end;
function twice(y:double):real;
begin twice:=y*2.0 end;
begin
 x[3000]:=16777216.0;
 incval(x[3000],1.25);
 writeln(twice(x[3000]-16777216.0):1:2)
end.
