program edges(output);
var x, i: integer;
    b: array[0..2] of integer;
function plus(a,b: integer): integer;
var tmp: integer;
begin
  tmp := a+b;
  plus := tmp
end;
procedure bump;
begin
  x := x+1
end;
begin
  x := 0;
  for i := 3 to 2 do x := 10;
  for i := 2 downto 3 do x := 20;
  while x < 0 do x := 30;
  repeat bump until x >= 1;
  writeln(x);
  b[0] := 4;
  b[2] := 7;
  if x = 1 then
    if b[2] <> 7 then x := 40 else x := plus(b[0], b[2]);
  writeln(x);
  for i := 32767 to 32767 do bump;
  writeln(x)
end.
