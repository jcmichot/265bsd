program numarr(output);
var a:array[-2..10000] of longint;
begin
 a[-2]:=70000; a[9000]:=a[-2]*3+9;
 writeln(a[9000])
end.
