program numproc(output);
var x:longint;
procedure bump(var a:longint; b:longint);
var temp:longint;
begin temp:=b+10; a:=a+temp; b:=0 end;
function twice(y:longint):longint;
begin twice:=y*2 end;
begin x:=70000; bump(x,x);writeln(twice(x)) end.
