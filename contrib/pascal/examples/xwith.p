program xwith(output);
type mode=(first,second);
     cell=record key:longint; case tag:mode of
     first:(a:double); second:(b:real) end;
var c:cell;
begin
 with c do begin key:=70000;tag:=first;a:=16777217.25 end;
 if c.b=16777217.25 then writeln(c.key)
end.
