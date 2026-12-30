program numspan(output);
type sample=record id:integer; v:double end;
var a:array[1..3200] of sample; i,n:integer;
begin
 for i:=3000 to 3199 do a[i].v:=16777216.0+i;
 n:=0;
 for i:=3199 downto 3000 do
   if a[i].v=16777216.0+i then n:=n+1;
 writeln(n)
end.
