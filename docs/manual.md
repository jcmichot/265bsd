# Console manual

Log in at the console, then use `id`, `pwd`, `ls -la`, `df -h` and
`mount` to check the session. Use `man` followed by a command name to
read its manual. File names on V7 are limited to fourteen characters per
component. Use `./program` to run a binary in the current directory.

See [accounts](TECH.md#console-login), [editors](editor.md), [storage](TECH.md#storage),
[networking](NET.md) and [programming tools](LANGUAGES.md#native-compilers).

## Shell and console

Interactive shells refresh three shell variables at line entry and submission\. The default environment exports COLUMNS, LINES and TERM\. BRK 54 with argument 0 returns columns and rows at $9F80 and $9F81\. Argument 1 takes a zero\-based row and column in the same bytes and rejects off\-screen coordinates\. The libc wrapper accepts descriptors 0 through 2 for the shared console and reports zero pixel dimensions\. There is no SIGWINCH\.

The interactive shells share line editing and history\. Ctrl\-P and Ctrl\-N recall commands, Ctrl\-A and Ctrl\-E move to the ends of the line, and Tab completes names\. Ctrl\-K and Ctrl\-O delete to the end of the line\. At the end of a line, Ctrl\-K retains the Apple keyboard’s up\-arrow function\.

Ctrl\-D on an empty line leaves the current shell\. A nested shell returns to its caller\. Leaving the main shell ends the console session and triggers a restart by `init`\.

### Native curses

The library provides immediate\-mode output on one screen\. There is no window tree, terminfo database, color API or deferred refresh\. `getch` reads the console\. `refresh` and `endwin` require no screen\-buffer copy\. Link with `cc -c demo.c` followed by `cc -o demo demo.o -lcurses`\. The same routines are available through libc for single\-source builds\.

```c
#include <sys/ioctl.h>
#include <curses.h>
struct winsize ws;

main()
{
    if (ioctl(1, TIOCGWINSZ, &ws) == ERR)
        return 1;
    initscr();
    move(LINES / 2, COLS / 2 - 3);
    addstr("265BSD");
    refresh();
    getch();
    endwin();
    return 0;
}
```

The tests in `tests/console-current.py` compile and execute a native program\. `tests/devices-current.py` drives simulated slot ROMs, registers and socket rings\. These tests do not verify electrical timing, analog video output, firmware variants or a physical network connection\.

## Command search and games

Both shells start with PATH=/bin:/usr/bin:/usr/local/bin\. Use Tab to
complete a command\. Optional programs live in /usr/local/bin\. Data files
for the games are under /usr/games\. Press Escape to leave a game\.

```
echo $PATH
ls /usr/local/bin
arithmetic + 12
quiz state capital
man backgammon
```

The process loader, the foreground loader and the pipe classifier
share findCommand in kernel\-src/hw\.s\. A slash bypasses PATH\. The final
variable slot holds PATH outside the scheduler scratch area\. The value
can contain up to 42 characters\. After the listed directories, a bare
name still falls back to the current directory for native build scripts\.
Use explicit paths in untrusted working directories\. A new console
shell gets the default PATH on respawn\.

Games are cross\-built as individual 65C02 a\.out commands\. They need no
host process at run time\. The V7 reference files are in contrib/v7/games\.
The active ports and console adapter are in x80/games\.

- fish retains the V7 card logic and corrects the order of the mark arguments\.
- backgammon uses compact move records and examines up to 128 candidates\.
  It retains the V7 human move interface including voluntary passes\.
- arithmetic retains operand weighting\. Enter q for counts\. Timed scores
  and floating point averages are omitted\.
- fortune uses integer reservoir sampling\. hangman uses a 3866\-word
  subset of the V7 dictionary and accepts a custom word list\.
- quiz keeps the V7 answer grammar, including optional text and alternatives\.
  The supplied tables reflect 1979\. The original index entry pointing
  outside the distribution to a private German file has been removed\.
- chess uses V7 center weights with a new one\-ply 65C02 engine\. The
  PDP\-11 search routines, book, saved games and draw rules are absent\.
- lantern is an original exploration game\. V7 wump is not included\.
