program numfile(output);
var f:file of longint; n:longint;
begin
 assign(f,'nums.bin');rewrite(f);
 f^:=-70000;put(f);f^:=2147483647;put(f);close(f);
 reset(f);n:=f^;get(f);
 writeln(n);writeln(f^);get(f);
 if eof(f) then writeln(42);
 close(f)
end.
