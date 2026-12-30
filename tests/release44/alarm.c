/* Compile with the guest cc. Expect OK, then signal 14 and status 142
 * in dmesg. The test runner bounds execution if the timer never fires. */
#include <unistd.h>
main()
{
    int first, left;
    first = alarm(30);
    left = alarm(0);
    if (first != 0 || left <= 0) {
        puts80("FAIL");
        return 1;
    }
    puts80("OK");
    alarm(1);
    for (;;) getpid();
}
