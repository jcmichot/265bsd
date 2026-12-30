program numloop(output);
var i,s:integer; a:array[-2..2] of integer32;
begin
 s:=0;
 for i:=-2 to 2 do a[i]:=70000+i;
 for i:=2 downto -2 do s:=s+a[i];
 writeln(s)
end.
