program structs(output);
type point=record x,y:integer end;
     box=record origin:point; data:array[-2..2] of integer end;
var a,b:box; items:array[-1..1] of box;
begin
 a.origin.x:=15; a.origin.y:=9; a.data[-2]:=18;
 b:=a; a.origin.x:=0;
 items[-1].origin.y:=b.origin.x+b.origin.y+b.data[-2];
 writeln(items[-1].origin.y)
end.
