program numrec(output);
type sample=record id:integer; v:double; f:single end;
var x,y:sample;
begin
 x.id:=70000; x.v:=16777216.0; x.f:=1.5;
 y:=x; x.id:=0;
 writeln(y.id);writeln(y.v+1.0-y.v+y.f:1:2)
end.
