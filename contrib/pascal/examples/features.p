program demo(output);
var i, total: integer;
    a: array[2..5] of integer;

function square(n: integer): integer;
begin
  square := n * n
end;

procedure add(n: integer);
begin
  total := total + n
end;

begin
  total := 0;
  for i := 2 to 5 do a[i] := square(i);
  for i := 5 downto 2 do
    if a[i] > 9 then add(a[i]) else add(1);
  writeln(total);
  i := 3;
  while i > 0 do begin
    total := total + i;
    i := i - 1
  end;
  writeln(total);
  repeat
    total := total - 2
  until total <= 43;
  writeln(total)
end.
