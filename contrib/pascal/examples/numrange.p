program numrange(output);
const lower=-2; upper=2;
type colour=(red,green,blue);
     domain=lower..upper;
     grid=array[domain,colour] of double;
var a:grid;
begin
 a[lower,blue]:=16777217.25;
 a[upper,red]:=a[lower,blue]-16777216.0;
 writeln(a[upper,red]:1:2)
end.
