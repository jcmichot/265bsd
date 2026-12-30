program bounds(output);
var a:array[1..100,1..200] of integer;
    i:integer;
begin
  a[100,200] := 17;
  i := 201;
  writeln(a[3,i])
end.
