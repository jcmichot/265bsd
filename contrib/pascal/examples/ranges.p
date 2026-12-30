program ranges(output);
type colour=(red,green,blue); digit=0..9;
var c:colour; i:digit; a:array[colour] of integer;
begin
 c:=green;
 a[c]:=7;
 i:=a[c]+2;
 writeln(i)
end.
