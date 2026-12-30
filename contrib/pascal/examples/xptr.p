program xptr(output);
type ref=^node;node=record id:longint; val:double; link:ref end;
var p,q:ref;
begin
 new(p);p^.id:=70001;p^.val:=16777217.25;
 new(q);q^.link:=p;
 writeln(q^.link^.id);
 if q^.link^.val>16777217.0 then writeln(1);
 dispose(q);dispose(p)
end.
