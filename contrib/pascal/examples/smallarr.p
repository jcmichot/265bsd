program smallarr(output);
var i,s:integer; a:array[2..6] of integer;
begin
  s:=0;
  for i:=2 to 6 do a[i]:=i*2;
  for i:=6 downto 2 do s:=s+a[i];
  writeln(s+a[2])
end.
