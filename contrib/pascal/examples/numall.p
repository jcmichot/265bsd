program numall(output);
type sample=record id:integer; v:double end;
     table=array[-1..1999] of sample;
var a:table; f:file of sample; s:sample;
procedure update(var tab:table; item:sample);
begin
 item.id:=item.id+1;
 item.v:=item.v+0.25;
 tab[1999]:=item
end;
begin
 s.id:=70000; s.v:=16777217.0; update(a,s);
 assign(f,'all.bin');rewrite(f);
 f^:=a[1999];put(f);close(f);
 reset(f);a[-1]:=f^;close(f);
 writeln(s.id);writeln(a[-1].id);
 if a[-1].v=16777217.25 then writeln(42)
end.
