program nested(output);
var x:integer;
procedure outer(var total:integer; step:integer);
var local:integer;
  procedure add(var target:integer);
  begin
    target:=target+local+step
  end;
begin
  local:=4;
  add(total)
end;
begin
  x:=10;
  outer(x,3);
  writeln(x)
end.
