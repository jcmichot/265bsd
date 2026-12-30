# The native make dispatcher runs each process in order and stops on error.
# A failed job retains its private directory for diagnosis.
all:
	mkdir /tmp/pcjob
	/lib/pascalc $(SRC) a io i layout l data d flow f parse t bind b gen raw post g.c
	cc -c -o /tmp/pcjob/g.o /tmp/pcjob/g.c
	/lib/pasrt -link $(OUT) /lib/poutput.o
	/lib/pasclean
	rmdir /tmp/pcjob
	echo PC DRIVER OK
