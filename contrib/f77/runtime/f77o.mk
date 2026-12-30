# The native make dispatcher runs each pass in order and stops on error.
# A failed job retains its private directory for diagnosis.
all:
	/lib/f77skip f77io /tmp/f77job/u /tmp/f77job/i
	/lib/f77skip f77rel /tmp/f77job/i /tmp/f77job/l
	/lib/f77skip f77cargs /tmp/f77job/l /tmp/f77job/a
	/lib/f77skip f77type /tmp/f77job/a /tmp/f77job/z
	/lib/f77skip f77index /tmp/f77job/z /tmp/f77job/j
	/lib/f77skip f77complex /tmp/f77job/j /tmp/f77job/k
	/lib/f77skip f77ctl /tmp/f77job/k /tmp/f77job/v
	/lib/f77skip f77share /tmp/f77job/v /tmp/f77job/w
	/lib/f77skip f77bound /tmp/f77job/w /tmp/f77job/x
	/lib/f77decl /tmp/f77job/x /tmp/f77job/t
	/lib/f77skip f77math /tmp/f77job/t /lib/f77math.tbl /tmp/f77job/m
	/lib/f77parse /tmp/f77job/m /lib/f77.tbl /tmp/f77job/r
	/lib/f77sem /tmp/f77job/m /tmp/f77job/r /tmp/f77job/s
	/lib/f77gen /tmp/f77job/s /tmp/f77job/h.c
	/lib/f77static /tmp/f77job/s /tmp/f77job/h.c /tmp/f77job/g.c
	cc -c -o /tmp/f77job/g.o /tmp/f77job/g.c
	/lib/f77ovld -o $(OUT) /tmp/f77job/g.o /lib/libF77.a /lib/libI77.a -lc
	/bin/f77 -clean
	rmdir /tmp/f77job
	echo F77 DRIVER OK
