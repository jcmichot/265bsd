program typed(output);
const limit=3; letter='K'; yes=true; delta=-2;
type flag=boolean; initial=char; vector=array[1..limit] of initial;
var good:flag; c:initial; a:vector;
begin
  c:=letter;
  a[limit]:=c;
  good:=not false and yes or false;
  if good and (a[3]='K') then writeln(a[3],good,delta);
  writeln(not good)
end.
