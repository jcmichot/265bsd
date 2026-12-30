{$wide}
program numint(output);
type pair=record a,b:integer end;
var x:array[0..1] of pair;
procedure multiply(var p:pair);
begin p.b:=p.a*400 end;
begin
 x[1].a:=300; multiply(x[1]); writeln(x[1].b)
end.
