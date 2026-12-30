program matrix(output);
var a:array[2..51,3..130] of integer;
    i,j:integer;
begin
  i := 51;
  j := 130;
  a[2,3] := 251 div 10;
  a[i,j] := 251 mod 10;
  a[3,3] := 12;
  writeln(a[2,3]*100+a[3,3]+a[51,130])
end.
