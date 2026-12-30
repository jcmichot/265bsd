# The native make dispatcher runs each overlay in order and stops on error.
# A failed job retains its private directory for diagnosis.
all:
	mkdir /tmp/f77job
	/bin/f77lex $(SRC) /tmp/f77job/t
	/bin/f77parse /tmp/f77job/t /lib/f77.tbl /tmp/f77job/r
	/bin/f77sem /tmp/f77job/t /tmp/f77job/r /tmp/f77job/s
	/bin/f77gen /tmp/f77job/s /tmp/f77job/g.c
	cc -c -o /tmp/f77job/g.o /tmp/f77job/g.c
	cc -c -o /tmp/f77job/p.o /fprint.c
	ld -X -o $(OUT) /tmp/f77job/g.o /tmp/f77job/p.o -lc
	rm /tmp/f77job/t
	rm /tmp/f77job/r
	rm /tmp/f77job/s
	rm /tmp/f77job/g.c
	rm /tmp/f77job/g.o
	rm /tmp/f77job/p.o
	rmdir /tmp/f77job
	echo F77 DRIVER OK
