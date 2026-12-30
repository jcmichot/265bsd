program numrw(output);
var f:file of single; v:single;
begin
 assign(f,'real32.bin');rewrite(f);
 write(f,1.25); write(f,-2.5);close(f);
 reset(f);read(f,v);if v=1.25 then writeln(1);
 read(f,v);if v<0.0 then writeln(2);
 if eof(f) then writeln(3);close(f)
end.
