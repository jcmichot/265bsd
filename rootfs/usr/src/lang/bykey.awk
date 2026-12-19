{ total[$1] += $2 }
END { for (key in total) print key,total[key] }
