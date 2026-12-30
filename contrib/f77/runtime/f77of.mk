# The native make dispatcher runs each pass in order and stops on error.
# A failed job retains its private directory for diagnosis.
all:
	/lib/f77decl /tmp/f77job/u /tmp/f77job/t
	/lib/f77parse /tmp/f77job/t /lib/f77.tbl /tmp/f77job/r
	/lib/f77sem /tmp/f77job/t /tmp/f77job/r /tmp/f77job/s
	/lib/f77gen /tmp/f77job/s /tmp/f77job/h.c
	/lib/f77static /tmp/f77job/s /tmp/f77job/h.c /tmp/f77job/g.c
	cc -c -o /tmp/f77job/g.o /tmp/f77job/g.c
	/lib/f77ovld -o $(OUT) /tmp/f77job/g.o /lib/libF77.a /lib/libI77.a -lc
	/bin/f77 -clean
	rmdir /tmp/f77job
	echo F77 DRIVER OK
