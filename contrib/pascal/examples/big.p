program big(output);
var a:array[1..20000] of integer;
    i,s:integer;
begin
  a[1] := 111;
  a[8193] := 222;
  a[20000] := 333;
  a[14000] := -17;
  s := 0;
  for i := 1 to 3 do
    s := s + a[1] + a[8193] + a[20000] + a[14000];
  writeln(s)
end.
