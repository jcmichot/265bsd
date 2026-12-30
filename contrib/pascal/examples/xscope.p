program xscope(output);
var x:double;
procedure outer(var total:double; step:double);
var local:double;
 procedure mid(delta:double);
   procedure add;
   begin total:=total+local+step+delta end;
 begin add end;
begin local:=0.25; mid(0.5) end;
begin
 x:=16777216.0; outer(x,1.0);
 writeln(x-16777216.0:1:2)
end.
