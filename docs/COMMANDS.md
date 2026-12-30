# Command reference

## V7 regular expressions

Use grep for basic regular expressions, egrep for extended expressions
and fgrep for literal text\. Quote patterns so the shell leaves ^ and \|
intact\. The same basic syntax works in sed, ed and vi0\. The extended
syntax also works in awk\.

```
grep -n '^root:' /etc/passwd
ls /bin | egrep '^(grep|egrep|fgrep)$'
```

The original grep\.c and egrep\.y are in contrib/v7\. The driver in
x80/re adapts V7 selection, counters and output to the foreground ABI\.
It reads 512\-byte blocks, accepts lines of up to 1024 bytes and stores
up to 510 bytes of patterns\. The command returns 0, 1 or 2 internally\.
The foreground loader reports both failure cases as shell failure\.

The basic engine shares sed bytecode, bracket sets, nine captures and
backreferences\. It bounds recursive matching at 12 levels\. grep limits
each pattern to 255 bytes and compiled code to 256 bytes\. The extended
engine uses the V7 egrep grammar with a precedence parser and computes
follow sets on demand\. It allows 95 tree nodes including the end marker,
eight character classes and six nested groups\. Both target ASCII text\.
Modern POSIX intervals and named classes are outside this V7 subset\.

grep and egrep link their engines directly\. sed separates compilation
and execution once per invocation\. ed, vi0 and awk share a resident
bridge at $8000\-$81FF\. On the first regex request the bridge saves
the caller bytes, loads /lib/bre or /lib/ere at $8200, and saves the
pristine engine before its first instruction\. Subsequent requests copy
code in both directions via Xapi\.aux, using 512\-byte chunks\. No edited
text, open file or match pointer lives in a cached code frame\.

The bridge uses the exclusive foreground MB1 windows $1000\-$1FFF\.
awk needs 14 chunks across logical banks 2 and 3 &#40;four AUX banks total&#41;\.
ed and vi0 need 22 across banks 2 through 4 &#40;five AUX banks total&#41;\.
Logical indices go through bankmap\. The cache lasts for one command\.
Another command may reuse those frames\. No allocation persists across
exec\. The engine is reinitialized for each call\. This is a code cache,
not a cache of compiled patterns\.

With insufficient banks, the bridge reloads the engine and restores the
caller via VFS for each attempt\. Keep the binaries at their installed
paths\. vi0 has four 512\-byte text pages, a literal fast path and a
511\-byte line limit for regex searches\. Editor replacement text remains
literal\. Use sed for capture expansion or longer lines\.

## V7 stream editor

The V7 stream editor `sed` reads files in 512\-byte blocks\. Pattern and hold spaces each accept up to 1024 bytes\. Use man sed for commands and limits\.

The original files are in contrib/v7/sed\. The port in x80/sed uses two overlays\. The foreground loader starts /bin/sed at $8000\. sed0 compiles addresses, regular expressions, labels and commands\. The resident page calls the VFS to load /lib/sedrun at $8100\-$B3FF\. The interpreter reuses compiled pointers at $B400\-$BFFF\. The linker bounds the two images and the build compares their shared layouts\. The substitution buffer uses foreground scratch at $7100\. No temporary file or extra RAMWorks bank is required for this handoff\.

The script compiler accepts up to 47 commands and 1800 bytes of compiled expressions and text\. Lines exceeding the buffer limit produce an error\. Pattern matching uses the V7 bytecode and a bounded recursive matcher\. The shell preserves quoted spaces in sed arguments\. As with other foreground overlays, pipelines use the shell’s staging area\. For large inputs, supply the filename directly\. The w command opens and truncates its output during script compilation\.

```
sed -n '1,5p' /etc/motd
```

## Lex, yacc and awk

Both lex and yacc accept piped input without a filename or with \-\. The host builds the three binaries for the 65C02\. Native PCC can compile small generated C programs\. The examples below use a fresh working directory with no previous generator output\.

Definitions, literal strings, character classes, dot and greedy \*, \+ and ? are available\. The longest candidate wins, with ties in source order\. No backtracking within a rule, groups, alternation or start conditions\. Input is split at LF or 128 bytes\. Up to 16 definitions, 24 rules and 6144 source bytes\.

Limits: 6144 source bytes, 15 terminals, 30 user symbols, 23 productions, 94 item positions, 39 states and 46 parser stack entries\. Symbols must be at most 13 bytes\. No error recovery, typed values or mid\-rule actions\.

BEGIN, END, NR, NF, $0, $1 to $32, $NF, FS, OFS, length&#40;&#41;, print, printf &#40;%s and %d&#41;, next, exit, assignments, \+=, \-=, \+\+, integer arithmetic and comparisons\. Patterns support /text/, ~, \!~, dot, anchors and star\. Use for &#40;k in a&#41; print k,a&#91;k&#93; to iterate keys\.

The original Research Unix sources are preserved in contrib/v7\. The implementations in x80 use the foreground ABI\. The SLR generator computes nullable, FIRST and FOLLOW sets, then builds LR&#40;0&#41; item sets\. Shift wins an unresolved shift/reduce conflict and the earlier production wins a reduce/reduce conflict\. Generated programs still have to fit the 7424\-byte BRK link limit\. Use a pipe because shell input redirection appends a file argument\.

```sh
cd /usr/src/lang
awk -f bykey.awk rows
lex math.l
yacc -d math.y
cc -o math y.tab.c
cat formula | math
```

The calculator prints  `answer 14`\.

## V7 utilities and libc

The system provides cal, checkeq, comm, factor, false, fgrep, join, look, primes, random, split, true, tsort, tty and yes\. Use man followed by a command name for options\. The external true and false binaries coexist with shell builtins\.

The PCC library adds time, alarm, sleep, index, rindex, swab, ltol3, l3tol, atol, srand, rand, dup, pipe, kill, isatty, mkdir and rmdir\. See man v7lib\. PCC handles the 32\-bit return from atol\. The routines use the 65C02 calling convention and the local BRK interface\.

Each reader in a two\-input filter copies a block from the shared BRK window into a private 128\-byte buffer before writing output\. For repeated keys, join rewinds the second input using its logical byte offset\. Use sorted LF\-delimited text and a seekable second file\. Field lists are limited to 20 fields per input line and 383 bytes per line\.

Use fgrep for literal patterns\. The combined pattern limit is 1024 bytes including terminators\. Input lines may contain 511 bytes\. Use look with an explicit file when the dictionary is absent\. Use shell redirection for uniq output\. Numeric factorization uses unsigned 32\-bit values\.
