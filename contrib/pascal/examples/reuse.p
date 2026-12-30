program reuse(output);
type link=^node; node=record v:integer; next:link end;
var a,b,c,d:link;
begin
 new(a); new(b); new(c);
 a^.v:=12; c^.v:=13;
 dispose(b); new(d); d^.v:=17;
 writeln(a^.v+c^.v+d^.v);
 dispose(a); dispose(d); dispose(c);
 new(a); a^.v:=123; writeln(a^.v); dispose(a)
end.
