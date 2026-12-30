program binary(output);
var f:file of integer; n:integer;
begin
 assign(f,'nums.bin');rewrite(f);
 f^:=-1234;put(f);f^:=30000;put(f);close(f);
 reset(f);n:=f^;get(f);
 writeln(n);writeln(f^);get(f);
 if eof(f) then writeln(42);
 close(f)
end.
