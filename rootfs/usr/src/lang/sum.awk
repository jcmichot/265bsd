BEGIN { print "start" }
{ sum += $2; a[$1] += $2 }
END { print NR,sum,a["red"] }
