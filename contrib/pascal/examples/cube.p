program cube(output);
type colour=(red,green,blue);
var a:array[-1..1,colour,1..2] of integer; i:integer;
begin
 for i:=-1 to 1 do a[i,blue,2]:=i+4;
 writeln(a[-1,blue,2]+a[1,blue,2])
end.
