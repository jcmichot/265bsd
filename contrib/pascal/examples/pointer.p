program pointer(output);
type ref=^node; node=record key:integer; link:ref end;
var p:ref;
begin
 new(p); p^.key:=42; p^.link:=nil;
 writeln(p^.key);
 dispose(p); new(p); p^.key:=77;
 writeln(p^.key); dispose(p)
end.
