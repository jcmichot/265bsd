program numdbl(output);
var f:file of real; x:double;
begin
 assign(f,'real.bin'); rewrite(f);
 f^:=-123456.75; put(f); f^:=16777217.125;put(f);
 close(f);reset(f); x:=f^;get(f);
 if x<0.0 then writeln(1);
 if f^>16777217.0 then writeln(2);
 close(f)
end.
