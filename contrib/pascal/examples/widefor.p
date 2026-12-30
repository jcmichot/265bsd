{$wide}
program loop(output);
var i,j,n:longint;
begin
  for j:=1 to 10 do begin
    n:=0;
    for i:=1 to 100 do n:=n+i
  end;
  writeln(n)
end.
