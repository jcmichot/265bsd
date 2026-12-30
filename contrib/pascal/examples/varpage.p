program varpage(output);
type table=array[1..30000] of integer;
var a:table;
procedure change(var x,y:integer);
begin
  x:=x+1;
  y:=x+y;
  x:=x+y
end;
begin
  a[1]:=10;
  a[30000]:=20;
  change(a[30000],a[1]);
  writeln(a[1]);
  writeln(a[30000])
end.
