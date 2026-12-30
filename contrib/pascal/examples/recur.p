program recur(output);
function fact(n:integer):integer;
begin
  if n=0 then fact:=1 else fact:=fact(n-1)*n
end;
begin writeln(fact(5)) end.
