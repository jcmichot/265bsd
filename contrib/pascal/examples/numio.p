program numio(output);
type sample=record id:longint; f:single; v:double end;
var f:file of sample; s:sample;
begin
 assign(f,'vals.bin');rewrite(f);
 s.id:=-70000; s.f:=1.5; s.v:=16777217.25;
 f^:=s; put(f);close(f);
 reset(f);s:=f^;close(f);
 writeln(s.id); if s.v>16777217.0 then writeln(42)
end.
