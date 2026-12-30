program full(output);
var a:array[1..32767] of integer;
    i,n:integer;
begin
  for i := 1 to 32767 do a[i] := i;
  n := 0;
  for i := 32767 downto 1 do
    if a[i] = i then n := n+1;
  writeln(n)
end.
