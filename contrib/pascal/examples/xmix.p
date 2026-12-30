program xmix(output);
type flags=set of 0..255;
     ref=^node;
     node=record id:longint; bits:flags;
          case tag:integer of
          1:(reading:double); 2:(alias:real) end;
var p:ref; result:longint;
procedure outer(var total:longint);
var step:longint;
 procedure apply;
 begin
   if 255 in p^.bits then total:=p^.id+step
 end;
begin step:=9; apply end;
begin
 new(p);
 p^.id:=70000; p^.bits:=[0,255];
 p^.tag:=1; p^.reading:=16777217.25;
 result:=0;
 if p^.alias=16777217.25 then outer(result);
 writeln(result); dispose(p)
end.
