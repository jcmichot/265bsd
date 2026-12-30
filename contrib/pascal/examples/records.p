program records(output);
type pair=record a,b:integer; case tag:integer of
  1:(x:integer); 2:(y:integer) end;
var r:pair;
begin
 with r do begin a:=7; b:=8; tag:=1; x:=a+b end;
 writeln(r.y)
end.
