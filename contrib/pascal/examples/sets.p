program sets(output);
type digits=set of 0..15;
var a,b,c:digits;
begin
 a:=[1,3..5]; b:=[4,6];
 c:=(a+b)-[3];
 if (6 in c) and not (3 in c) then writeln(42);
 if a*b=[4] then writeln(7);
 if b<=c then writeln(9)
end.
