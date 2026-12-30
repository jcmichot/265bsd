program sparse(output);
var a:array[1..15000] of longint;
begin
  a[14999]:=70123;
  a[8000]:=45678;
  a[3000]:=77111;
  writeln(a[14999]);
  writeln(a[3000]);
  writeln(a[8000]);
  a[14999]:=123456;
  writeln(a[8000]);
  writeln(a[14999])
end.
