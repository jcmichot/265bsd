program combine(output);
label 100;
type colour=(red,green,blue);
var c:colour;
procedure printcolour(n:colour);
begin
  case n of
    red:writeln(1);
    green:writeln(2);
    blue:writeln(3)
  end
end;
begin
 c:=green;
 goto 100;
 writeln(0);
 100: printcolour(c)
end.
