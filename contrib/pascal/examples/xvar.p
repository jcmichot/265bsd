program xvar(output);
type value=record id:integer; case tag:integer of
 1:(x:double);2:(y:real);3:(a,b:longint) end;
var r,s:value;
begin
 r.id:=70000;r.tag:=1;r.x:=16777217.25;s:=r;
 r.x:=0.0;writeln(s.id);
 if s.y=16777217.25 then writeln(42)
end.
