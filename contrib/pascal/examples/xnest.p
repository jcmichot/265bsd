program xnest(output);
var x:longint;
procedure outer(var total:longint; step:longint);
var local:longint;
 procedure add(n:longint);
 begin total:=total+local+step+n end;
begin local:=4; add(3) end;
begin x:=70000; outer(x,5);writeln(x) end.
