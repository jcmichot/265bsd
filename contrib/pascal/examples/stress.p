program stress(output);
var a:array[1..30000] of integer;
    i,s:integer;
procedure verify(n:integer);
var t:array[1..2767] of integer;
begin
  t[1] := n;
  t[2767] := a[30000] + t[1];
  a[1] := a[1] + t[2767]
end;
begin
  i := 1;
  while i <= 30000 do begin
    a[i] := i;
    i := i+251
  end;
  a[30000] := 150;
  verify(11);
  verify(22);
  s := 0;
  i := 252;
  while i <= 30000 do begin
    if a[i] = i then s := s+1;
    i := i+251
  end;
  writeln(s);
  writeln(a[1]);
  writeln(a[30000])
end.
