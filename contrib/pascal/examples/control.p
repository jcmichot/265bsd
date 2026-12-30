program control(output);
label 10,20;
type colour=(red,green,blue); digit=0..9;
var c:colour; i:digit;
begin
 c:=green; i:=0;
 10: i:=i+1;
 if i<3 then goto 10;
 case c of
 red,blue: writeln(0);
 green: writeln(i)
 end;
 goto 20;
 writeln(99);
 20: writeln(42)
end.
