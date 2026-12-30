program xfreed(output);
type ref=^cell;cell=record n:longint end;
var p,q:ref;
begin
 new(p);p^.n:=70001;q:=p;dispose(p);
 writeln(q^.n)
end.
