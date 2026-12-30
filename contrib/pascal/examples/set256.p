program set256(output);
type bits=set of 0..255;
var a,b:bits;
begin
 a:=[0,127..130,255]; b:=a; a:=a-[255];
 if (255 in b) and not (255 in a) and (128 in a) then writeln(256);
 if a<=b then writeln(1)
end.
