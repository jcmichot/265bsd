program xflags(output);
type flags=set of 0..255;
var a,b:flags; n:longint;
procedure combine(var dest:flags; src:flags);
begin
 dest:=(src+[128,255])-[0];
 src:=[]
end;
begin
 n:=255;a:=[0,125..129];combine(b,a);
 if (n in b) and not (0 in b) then writeln(70000);
 if a*b=[125..129] then writeln(42);
 if 0 in a then writeln(1)
end.
