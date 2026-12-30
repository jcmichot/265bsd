program heapbig(output);
type ref=^node; node=record v:integer; link:ref end;
var i:integer; p,q:ref;
begin
 p:=nil;
 for i:=1 to 550 do begin new(q); q^.v:=i; q^.link:=p; p:=q end;
 writeln(p^.v);
 for i:=1 to 550 do begin q:=p; p:=q^.link; dispose(q) end;
 if p=nil then writeln(0)
end.
