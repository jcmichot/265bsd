program numplain(output);
type pair=record a,b:integer end;
var x:array[1..3] of pair; f:file of integer;
procedure multiply(var p:pair);
begin p.b:=p.a*400 end;
begin
 x[1].a:=300; multiply(x[1]);
 assign(f,'plain.bin');rewrite(f);write(f,x[1].b);close(f);
 reset(f);read(f,x[3].a);close(f);writeln(x[3].a)
end.
