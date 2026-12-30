program bounds(output);
var i,j,n,m:integer;
begin
  n:=0;
  m:=3;
  for i:=1 to m do begin
    for j:=m downto i do n:=n+1
  end;
  writeln(n)
end.
