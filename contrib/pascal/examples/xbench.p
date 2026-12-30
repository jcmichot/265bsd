program xbench(output);
type row=record key:longint; v:double end;
var a:array[1..5000] of row; i,n:longint;
begin
 i:=1;
 while i<=5000 do begin
   a[i].v:=16777216.0+i;
   i:=i+43
 end;
 n:=0; i:=4989;
 while i>0 do begin
   if a[i].v=16777216.0+i then n:=n+1;
   i:=i-43
 end;
 writeln(n)
end.
