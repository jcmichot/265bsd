program checkptr(output);
type ptr=^integer;
var p:ptr;
begin new(p); p^:=13; dispose(p); writeln(p^) end.
