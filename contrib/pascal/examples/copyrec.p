program copyrec(output);
type point=record x,y:integer end;
     box=record p:point; id:integer end;
var a:array[-2..1] of box; b:box; p:point;
begin
 b.id:=7; b.p.x:=15; b.p.y:=20;
 a[-2]:=b; b.p.x:=0;
 a[1].p:=a[-2].p;
 p:=a[1].p;
 writeln(a[-2].id+p.x+p.y)
end.
