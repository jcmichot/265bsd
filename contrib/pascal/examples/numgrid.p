program numgrid(output);
type row=record x:single; y:real end;
var a:array[-2..1,1..1000] of row;
begin
 a[1,1000].x:=1.5; a[1,1000].y:=70000.25;
 a[-2,1]:=a[1,1000];
 writeln(a[-2,1].x+a[-2,1].y:1:2)
end.
