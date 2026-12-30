program mutual(output);
function even(n:integer):boolean; forward;
function odd(n:integer):boolean;
begin
  if n=0 then odd:=false else odd:=even(n-1)
end;
function even;
begin
  if n=0 then even:=true else even:=odd(n-1)
end;
begin
  writeln(even(4));
  writeln(odd(4))
end.
