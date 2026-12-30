all:
	mkdir /tmp/pcjob
	/lib/pastype $(SRC) t num raw wrap g.c
	cc -c -o /tmp/pcjob/g.o /tmp/pcjob/g.c
	ld -X -o $(OUT) /lib/pnum.o /tmp/pcjob/g.o /lib/pprint.a -lc /lib/pend.o
	/lib/pasclean
	rmdir /tmp/pcjob
	echo PC DRIVER OK
