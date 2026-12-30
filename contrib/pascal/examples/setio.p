program setio(output);
type bits=set of 0..127;
var c:char; a:bits; f:file of char;
begin
 a:=[63,127]; assign(f,'byte.bin'); rewrite(f);
 if 127 in a then begin f^:='Q'; put(f) end;
 close(f); reset(f); c:=f^; writeln(c); close(f)
end.
