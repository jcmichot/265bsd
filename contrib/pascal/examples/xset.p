program xset(output);
type flags=set of 0..255;
var a,b:flags; i:longint;
begin
 i:=255; a:=[0,125..129,255]; b:=a-[125];
 if i in b then writeln(70000);
 if b<=a then writeln(1)
end.
