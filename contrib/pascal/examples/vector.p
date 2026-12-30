program vector(output);
type tab=array[1..20000] of integer;
var a:tab;
procedure change(var t:tab);
begin t[20000]:=t[1]+1 end;
begin a[1]:=41; change(a); writeln(a[20000]) end.
