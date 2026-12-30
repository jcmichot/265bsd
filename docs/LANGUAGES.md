# Languages and development tools

[Toolchain](#native-compilers) · [C and PCC](#kr-c-and-pcc) · [C89](#c89-and-ansi-c) · [Fortran](#native-fortran) · [Pascal](#pascal-x80) · [Assembler](#abi-and-linking) · [Linker](#host-linker-policy)

## Native compilers

The host builds the distribution\. Once booted, cc, as, ld, ld32, pc and
their passes execute on the 65C02\. A 128 KiB machine is sufficient\.
Only run one foreground build at a time\. The compilers share scratch
paths and memory windows\.

### C dialects and output models

/bin/cc and /bin/pcc are hard links\. Ordinary cc invokes the K&R
driver directly\. The \-kr switch is explicit\. The \-ansi switch selects
PCC ANSI TRANSLATION\-C89 under /lib/cca\. \-std=kr and \-std=c89
are alternate spellings\. ANSI defines `__PCC_ANSI__` and searches
/usr/include/ansi before /usr/include\. It remains a C89 subset\.
Use separate \-c invocations to mix translation units\. Declare the same
parameter widths in both units\. Use \-E for preprocessed text and \-S
for assembler source\. As usual on 265BSD, choose a new output name\.

```
cc -kr -c helpers.c
cc -ansi -c main.c
cc -mx80 -o demo main.o helpers.o
cc -mbrk -o classic main.o helpers.o
cc -ansi -mbrk32 -o large large.c
```

The selection applies at link time\. It does not change the compiler’s
own X80 footprint\. \-mauto retains the original policy\. A small job
uses classic BRK\. An oversized program is linked again for BRK32\.
\-mbrk rejects a payload over 7168 bytes and never promotes it\. The
environment can reduce the available space further\. \-mbrk32 and \-32
force a 32 KiB AUX arena including startup, text, data, BSS and heap\.
A process may use disk swap on the smallest configuration\.

\-mx80 supplies /lib/crtx80\.o and /lib/libcx\.a\. This foreground ABI
uses $8000 or $7000 for 16 or 20 KiB including startup and data\.
It supports argc and argv, console and pipe input, formatted output,
strings, arithmetic and fastalloc\. An X80 exit reports success or
failure to the shell\. Use BRK for process allocation, file descriptors
or fork\. A reference to an unsupported X80 libc symbol fails at link
time\. The older X80 ld \-X entry convention remains available\.

### Overlay contract

Compile each page separately\. Pass one object per \-V, in index order\.
The main program and any code that replaces a page must stay resident\.

```
cc -ansi -c first.c
cc -ansi -c second.c
cc -ansi -mx80 -o menu main.c -V first.o -V second.o
cc -mbrk -o small main.o -V first.o -V second.o
cc -mbrk32 -o large main.o -V first.o -V second.o
```

Declare int overlay&#40;int&#41; in ANSI or int overlay&#40;&#41; in K&R\. The call
returns zero after a successful load and \-1 on failure\. Check the
return value before calling any symbol in the window\. Index zero
selects first\.o\. After any failed load, consider the window invalid\.
Switching pages replaces their code, DATA and BSS\. Keep persistent
state in the resident program\. Pass pointers as arguments or use
resident accessors\. Avoid duplicate definitions of global storage\.

With \-V and no explicit model, cc chooses BRK32\. Its 8 KiB pages are
embedded in the executable and loaded at $A000\. Each X80 or classic
BRK overlay is stored in a sibling file named after the executable
with \.ov appended\. Keep this file at its original absolute path\.
The linker rejects an existing side file\. Use an output basename of
at most 11 characters and an absolute side path of at most 47 bytes\.
The common window is the size of the largest page rounded up to 128
bytes\. Resident code, runtime and window together must fit 16 KiB
for X80 overlays or the classic BRK budget\. Each page is at most
8192 bytes\. The X80 overlay runtime uses VFS and the classic runtime
uses open, seek, read and close\. They share the linker’s relocation
code with the embedded BRK32 writer\.

The linker can index up to 20 pages\. The shell’s argument and command
limits generally bind first\. A single\-source link carries a 47\-byte
plan including model, output name and overlay names\. For longer plans
compile with \-c first and link the \.o files\. The selector limits each
generated command to 125 bytes and 40 arguments\.

### K&R fast path

The installed pcc1 and pcc16 use a fully resident LR dispatch table\.
pcc65/fastlr\.py checks packed decisions against the original V7
tables when the host builds the image\. Shared shift suffixes, reduction
masks and sparse goto lists replace grammar page reads\. The bootstrap
sources retain the disk table and the original intermediate ABI\.
The preprocessor reuses the rest of each input block, discarding it on
a nested include\. A compact generator result up to 255 bytes travels
in MAIN from pcc2 to as\. Longer streams and explicit \-S use files\.

The assembler reads a V7 block at a time, parses complete lines in
place and retains split lines in the arena\. It looks up each mnemonic
once\. The linkers short\-circuit resolved library indexes\. Common
libc entries share the first index block\. Object and symbol stores
retain RAMWorks and V7 backing for larger builds\.

## Native Fortran

The example programs and a short guide are installed in /usr/local/f77.
Use a new output name for each build. The following program prints 42.

```sh
cd /usr/local/f77
f77 hello.f /tmp/hello
/tmp/hello
```

The X80 driver in /bin/f77 runs the front end, native K&R cc and
linker on the 65C02. The target option selects the generated program.
See the native compiler and Pascal sections for the other language drivers.

Save this fixed-form source as demo.f with six leading spaces per line.

~~~fortran
      PROGRAM DEMO
      INTEGER I
      I=6*7
      PRINT *,I
      END
~~~

~~~sh
f77 demo.f demo
demo
f77 -brk32 demo.f big
big
f77 -overlay demo.f ov
ov
~~~

The default is -x80. Use a fresh output name. Only one compilation can
own /tmp/f77job. If compilation fails, inspect that directory before
running f77 -clean and rmdir /tmp/f77job. Never clean an active job.
The overlay target supports one 8 KiB code/data window and no heap.
The compiler implements a subset of Fortran 77.

## Pascal X80

```
cd /usr/local/pascal
pc -o /tmp/demo xmix.p
/tmp/demo
pix hello.p
pxp profile.p
```

The examples above exercise the compiler, compile\-and\-run driver and
statement profiler\. xmix prints 70009\. The runtime uses the
classic X80 layout\. A larger address window would require relocating
its fixed references\. The linker rejects oversized Pascal programs\.
See man pc, man pix, man pxp and /usr/local/pascal/README for the
supported Pascal subset and its numeric and file options\.

### Running the examples

Use the default driver for pointer and set examples such as `checkptr.p`,
`pointer.p`, `reuse.p`, `sets.p` and `set256.p`. Select the compact
compiler with `pc -s` for `badcube.p`, `big.p`, `bounds.p`, `checkrange.p`,
`cube.p`, `full.p`, `large.p`, `mutual.p`, `ranges.p`, `setio.p`,
`smallarr.p`, `stress.p`, `varpage.p` and `vector.p`. Use `pc -w` for
`numforce.p`. Give each compilation a fresh output name.

The compiler rejects `wrong.p` (syntax error) and `exhaust.p` (array
too large). The bounds, pointer and truncated-file tests deliberately
trigger runtime diagnostics. After a failed compilation, inspect the
private spool before running `/lib/pasclean` and `rmdir /tmp/pcjob`.
Only clean it when no compilation is active.

## Native toolchain

### Executable format

The 65C02 `a.out` header contains eight little\-endian 16\-bit words\. In order, they hold the octal magic `0407`, code size, data size, BSS size, symbol table size, entry point, relocation field and flags\. The format is specific to the 265BSD ABI\.

|Flag                |Loader action                                         |
|--------------------|------------------------------------------------------|
|`A_PROC`            |Create a BRK process context                          |
|`A_RELOC`           |Apply relocations before execution                    |
|`A_CALL`            |Call the command through the kernel service table     |
|`A_CALL + A_BANKED` |Install a resident runtime and load code into RAMWorks|
|`A_NET` or `A_SHELL`|Select network or shell services                      |
|`A_VM`              |Load the runtime for the older `c4` compiler          |

A banked executable reserves `$8000–$8FFF` for the runtime, shared variables and entry points\. The active code module occupies up to 12 KiB at `$9000–$BFFF`\. Some passes reserve part of that window for buffers\. The executable on disk can be much larger than the active module\.

### K&R C and PCC

`/bin/cc` and `/bin/pcc` are hard links to the same executable\. PCC generates native 65C02 instructions\. The older compiler remains available as `/bin/c4`\.

A K&R function definition lists parameter names first and declares their types before the function body\. Save this example as `twice.c`\.

```c
#include <stdio.h>

twice(n)
int n;
{
    return n + n;
}

main()
{
    printf("%d\n", twice(21));
    return 0;
}
```

Run `cc -o twice twice.c`, then `./twice`\. The expected output is `42`\. Use `-E` to inspect preprocessed source, `-S` for assembly or `-c` for a relocatable object\.

### C89 and ANSI C

Use `c89 --ansi` for typed function definitions and prototypes. The
`c89` driver selects ANSI mode by default, so `--ansi` is optional.
The equivalent compiler commands are `cc -ansi`, `cc -std=c89` and
`cc -std=c90`. Plain `cc` and `pcc` continue to select K&R C.

Save the following program as `t.c`. The prototype declares the argument
and result types before the function is called. In this dialect,
`main(void)` explicitly declares a function with no arguments.

```c
int add(int, int);

int add(int x, int y)
{
    return x + y;
}

int main(void)
{
    if (add(20, 22) == 42)
        puts("OK");
    return 0;
}
```

```sh
c89 --ansi -o t t.c
./t
```

The expected output is `OK`. The ANSI preprocessor defines
`__PCC_ANSI__` and searches `/usr/include/ansi` before `/usr/include`
for angle-bracket includes. This provides the target's `limits.h`,
`stddef.h` and `stdarg.h`. Compile each translation unit separately
with `-c`. Both dialects share the calling convention and object format.
Match argument widths and return types across translation units.

The compiler implements a subset of C89. Integers and pointers occupy
16 bits, longs 32 bits and doubles 64 bits. Variadic arguments are
limited to one machine word each. Complex declarators, aggregate
initializers, macro rescanning and some conversions have restrictions.
The preprocessor has a 512-byte logical line buffer. Selecting ANSI mode
does not change the memory model or supply a complete hosted C library.

### Compiler passes

|Program  |Responsibility                                                     |
|---------|-------------------------------------------------------------------|
|`pcc`    |Driver, options, macros and include handling                       |
|`pcc1`   |Compact parser with 8-bit syntax tree indices                      |
|`pcc16`  |Restart parsing with 16-bit indices when the compact tree overflows|
|`pccpack`|Split a large tree into units the compact generator can process    |
|`pccx`   |Resolve labels and `goto` and handle selected initializer lists    |
|`pccw`   |Lower wide integer and floating-point operations to runtime calls  |
|`pcc2`   |Emit assembly from compact trees                                   |
|`pccg16` |Generate directly from a paged tree when packing is insufficient   |

Small programs take the compact path\. The driver invokes the other passes as required\.

The preprocessor stores eight 16\-byte include records starting at `$0E00`\. Each record keeps the parent filename, resume offset and conditional state\. The driver reuses the input buffer and reopens the parent file on return\. This limits nesting to eight files including the main source and leaves hardware stack space for disk access\.

Preprocessed text and tree nodes occupy logical 512\-byte pages\. The first pages use `$4000–$5FFF` in auxiliary banks 1–4\. Later pages use available space at `$A000–$BFFF`\. Only the overflow goes to `/tmp/.pcc.i`\. Logical page numbers are independent of physical bank selectors\.

### ABI and linking

A `char` occupies one byte\. An `int` or pointer occupies two, `long` and `float` four, and `double` eight\. Ordinary calls pass the first argument in A and X and the remaining arguments on the stack\. A and X also carry the low word of the result\. Wider results extend into zero page starting at `$32`\. Calls with wide parameters require a known signature\.

`as` produces relocatable objects\. `ld` links ordinary executables\. For larger programs, `osplit` cuts an object at global symbol boundaries\. An individual function must still fit its code window\. `bld` reads a `.gl` layout file, assigns shared globals a single address and emits call trampolines\.

A trampoline records the caller’s module and return address, loads the target module and restores the caller on return\. Selected recursive functions use the same path even for local calls\. The runtime can save the hardware stack page in RAMWorks\. Such calls must avoid pointers into a suspended stack frame\.

`bankcore` supports 63 call frames and `bankparse` supports 32\. The stack\-saving mechanism allows 20 nested snapshots\. These limits are separate from the number of process slots\.

Generated assembly can exceed 64 KiB\. When appending with `write(ino, size(ino), buffer, n)`, the ABI adapter preserves the high word of the file size\. The assembly file for `pccg16` reached 197,289 bytes during the self\-build\.

### Self\-hosting

The initial cross\-build uses `pcc65/crossdecl.py` to prepare temporary declarations for cc65\. The sources installed on the V7 filesystem retain K&R syntax\.

The compact parser uses an 11,200\-byte split limit so that the parser loop
and its private grammar tables share the final module\. The extended parser
splits its first module below $BC00 to keep both source pages accessible\.
The bank runtime passes X=3 for RAMRD or X=5 for RAMWRT before each
call to $D040\. The copy loop consumes X\.

The self\-build covers the eight programs listed above\. It uses existing copies of `as`, `osplit`, `bld`, libraries and grammar tables\. It does not rebuild the entire operating system\. The comparison logs are in `tests/second-current/compare.log` and `tests/third-current/compare.log`\.

## Extended native PCC declarations

The driver selects extra 65C02 passes before the LR parser\. pcctypes
maps identifiers of up to 31 characters to short object names and
expands large sets of simple typedefs and enum constants &#40;512 total&#41;\.
pccrec computes 16\-bit offsets for up to 128 flat struct or union types
and 1,024 fields\. pccframe lowers large fixed arrays and scalar groups
to accesses relative to a 16\-bit activation pointer\. The 8 KiB arena
is shared by live calls in the compilation unit\. Small functions keep
the page\-one ABI\. The bounds below describe the underlying generators\.
The compiler itself uses its compact bootstrap ABI\.

## Native PCC and BRK32

Both native PCC generators share a limit of 1,024 live variable
bindings per translation unit\. Globals, arguments, local statics and
active locals use the same pool\. Closing a block releases its entries\.
The active page holds 64 records\. Each record uses four bytes for the
binding, two for the source position and two for a hash link\. The
128 chain heads occupy 256 bytes\. Names remain in the source spool\.

After parsing, the generator takes unused RAMWorks pages above the
source and tree\. It spills the suffix to /\.pcc\.sym on V7\. A normal
return or compiler diagnostic removes the file it created\. An existing
file is never overwritten\. Classic and 16\-bit code generation still
allow 32 and 64 structure fields respectively, and eight tags each\.
The 80\-byte local frame, object limits and available code and data
space may constrain a program before the binding limit\.

cc \-o prog prog\.c and ld \-o prog /lib/crt0\.o prog\.o \-lc choose classic
fixed code for simple programs and scheduled BRK for heap users\. PCC
uses the CPU stack\. The ordinary limit is 7424 bytes, reduced to 6912
when a private environment is needed\. With an explicit memory contract
or alternative use the host limit of 6912 including heap and stack
&#40;default 0 and 256&#41;\. Use cc \-c first\. Sizes are decimal bytes\.

```
ld -H 512 -S 256 -o prog /lib/crt0.o prog.o -lc
ld -B big32 -o prog /lib/crt0.o prog.o -lc
ld -F front -o dual /lib/crt0.o prog.o -lc
```

\-B supplies a separately built BRK32 executable\. \-F supplies an X80
foreground executable, keeping the scheduled entry for execve in R65B\.
\-R requests a runtime descriptor without a foreground entry\. A zero
fixup count keeps PCC code at $8000\. Only use matching implementations\.
The linker validates containers, not program equivalence\. With \-B the
selected BRK32 implementation must provide its own memory primitives\.
\-X and \-M remain explicit overlay and module builds\. Plain PCC output
omits the symbol trailer\. Use nm on the \.o files\. The linker accepts 40 input units\.

```
cc -o prog prog.c
cc -32 -o prog prog.c
cc -c prog.c
ld32 -o prog prog.o -lc
```

Ordinary cc forwards oversized PCC links to /bin/ld32\. Use \-32 when
dynamic allocation needs more memory than the static image suggests\.
ld \-H can also trigger this path\. Neither requires a second program\.
Explicit \-F and \-R still use the descriptor builder and require \-B for
an oversized scheduled alternative\. The CPU stack remains on page one\.

ld32 applies native object relocations once at the AUX origin following
the selected startup\. /lib/pccsuper is a generic MP1 supervisor\. The
linker patches its 2 KiB page count and writes the entry point and heap
floor into the startup\. /lib/libc32\.a sends text through the BRK mailbox\.
The 32768\-byte arena includes a 512\-byte startup, or 2560 bytes with
the allocator, plus code, DATA, zero storage and heap\. Allocation also
costs block metadata\. PCC materializes \.space in object files\. After
relocation, ld32 omits all\-zero 2 KiB chunks from the executable\. The
MAP1 table carries the destination page for each stored chunk\. Omitted
bytes remain zero in memory and still count against the heap floor\.
The BRK32 startup sends puts and puts80 in packets of up to 128 bytes\.
A short write advances the string pointer only by the accepted count\.
Only the runtime is built on the host\. On a base IIe the supervisor uses
disk swap\. A free RAMWorks bank avoids that transfer when available\.
Do not link code that calls MAIN page\-three routines directly\.

On a 128 KiB IIe, a solo foreground yield still enters the scheduler\.
When no other task, alarm, interrupt key or system service needs AUX0,
the kernel resumes the same guest in place\. Direct local stdout can
also use this path because the 80\-column screen ends at $07FF\. Pipes,
files, capture, serial output and paging take the ordinary path\.
The scheduler saves the live stack from SP\+1 through $01FF plus all
eight guard bytes\. It checks the guard even after a task switch\.
The 10\-bit inode field of a secondary V7 mount covers inodes 1\.\.1023\.

## Host linker policy

The entry contract comes first\. The classic user\.cfg startup targets
$8000 with a 384\-byte stack reserve\. Its \.brk\.map file identifies the
scheduled ABI and supplies DATA and BSS sizes\. Flags 3 with a zero
relocation length indicate a fixed AUX\-safe image\. The polling scheduler
can still map it directly\. Nonempty legacy tables are still processed\.
Use a matching kernel for the zero\-length convention\.

tools/reloc0407\.py defaults to –mode auto\. Supply –heap and –stack
in bytes\. For a scheduled entry the linker resolves low, high and word
records at $8000 if text \+ DATA \+ BSS \+ heap \+ stack fits 6912 bytes\.
The fixed scheduled header uses the existing BSS field value 512 to
select the argv/envp window\. A larger job needs a valid –brk32 variant\.
When –x80 is supplied, auto keeps both entries in R65B\. Use –mode
foreground for X80 alone or –mode scheduled to omit the foreground
entry\. Use –mode runtime to keep runtime relocation even for one ABI\.
The linker does not infer a maximum heap from malloc calls or convert
calling conventions\. Overlay and MP1 builds keep their own startup code\.
These options apply to the host linker, not the native PCC toolchain\.

## Dynamic X80 object handling

The assembler and both linkers run as X80 commands\. They use a\.out objects and V7 archives\. The bootstrap linker `bld` has a separate limit of 40 entries\.

The linkers append selected objects to a shared page allocator on
demand\. One 512\-byte MAIN window holds 23 complete records\. Only
RAM\-backed pages consume frame IDs\. The page number, object number
and archive scan counters are 16\-bit\. Overflow pages use a dense V7
scratch file in /tmp\. Each accepted object must contribute at least
one byte to the linked image\. This bounds table growth by the target
image size without reserving space for the maximum at startup\.

The combined global namespace uses 16\-bit one\-based links\. A maximum
of 65,535 distinct global names can be represented\. Debug symbols
are omitted if they cannot fit a single a\.out trailer\. Individual
objects retain their 16\-bit section sizes, 12\-character symbol names, tv
4,095 symbol entries and 10,922 relocation entries\. The V7 archive
index uses 16\-bit member positions\. ranlib counts definitions, then
streams the rebuilt index in batches of 32 records\. The complete
archive still has to fit in 65,535 bytes\. Multiple archives can be
linked in order\.

as reads includes iteratively\. Each suspended file needs only an
eight\-byte resume record in the fast arena\. A single input buffer
serves the entire chain\. The current line uses the remaining MAIN
arena and the assembler checks for cycles before opening a child\.
Symbols and relocations share RAMWorks frames and spill to V7\. A
shortage of MAIN, disk space, or a target format overflow still fails
the command\. Additional RAMWorks cannot extend a 16\-bit a\.out field\.

## X80 linkers and libc arenas

The installed PCC toolchain, as, ld and ld32 remain X80\. ld32 emits
BRK32 programs\. Both linkers accept up to 255 selected objects in
total, including explicit startup files and selected library members\.
The limit counts objects, not arguments\. Archive size &#40;65,535 bytes&#41;,
index length &#40;256 records&#41;, output size, shell argument length and
symbol limits still apply\. The separate bootstrap bld has its own
40\-object table\.

One 512\-byte MAIN window holds 23 Unit records\. A shared faralloc pool
backs up to 12 pages and spills to /tmp/\.ld\.units when needed\. The
directory uses 12 bytes starting at $73A0\. The output window doubles
as a 32\-record archive index buffer during pass one\. The final dirty
page can be discarded after relocation\. No scratch file is needed for
the Unit table when at most 23 objects are selected\.

Native PCC programs include <arena\.h\> and link libc\. A caller supplies
an int state&#91;3&#93; descriptor and a separate writable buffer\. Initialize
with fastinit&#40;state, buffer, bytes&#41;, then use fastalloc&#40;state, bytes&#41;,
fastmark&#40;state&#41; and fastrelease&#40;state, mark&#41;\. The descriptor and buffer
must outlive all allocations\. Only release live marks from the same
arena\. Init and release return 1 on success\. A zero or overflowing
allocation returns NULL\. Fast arenas work with libc\.a and libc32\.a\.

In a conventional BRK process, faralloc&#40;low, high&#41; requests a byte
count split into two unsigned 16\-bit words\. It returns a nonzero
process\-local handle, or zero on failure\. farread and farwrite take
&#40;handle, buffer, count, offsetLow, offsetHigh&#41; and return the number
of bytes transferred or \-1\. farram counts 8 KiB RAM extents\. farfree
returns zero on success\. These libc entries reuse the xmem allocator
and swap\. Handles do not survive exec or pass to a child on fork\.
The BRK32 AUX runtime cannot pass its pointers to BRK 70\. Its libc32
omits the far entries\. The X80 tools share a separate internal page
API with compiler scratch storage, not process handles\.

## X80 memory arenas

The default PCC passes, as, ld and ld32 remain synchronous X80 tools\.
A tool runs at $8000 and uses the existing VFS entry points\. ld32
still produces BRK32 executables\. Its own executable is X80\.

The macro pool shares 3,568 bytes between persistent definitions and
temporary 384\-byte expansion frames\. Frames are reclaimed on return\.
With two nested expansions the guaranteed definition budget remains
2,800 bytes\. PCC reserves logical source and tree pages in order\.
The native K&R implementation keeps its existing cross\-pass page ABI\.

For host\-built X80 tools, x80/fastalloc\.h allocates from the end of BSS
to $BFFF\. fastinit starts a session, fastmark records the cursor, and
fastrelease rewinds it\. fastalloc rejects zero sizes and overflows\.
An allocation is uninitialised\. Pointers expire when their region is
released or the command chains\. This interface is only for tools that
own their full X80 window\. The assembler budgets one 128\-byte input
buffer per active source\. Both linkers allocate one 22\-byte Unit per
selected object\. The existing limit of 40 objects remains in force\.

x80/faralloc\.h is a foreground compiler allocator\. It assigns 512\-byte
pages from 8 KiB windows using the detected bank map\. Banks 1 through
4 lend $4000\-$5FFF and banks 5 through 15 lend $A000\-$BFFF\. ld and
ld32 keep banks 1 and 2 for output\. as shares the same frame cursor
between symbols and relocations\. Directory entries use logical frames
and do not contain CPU pointers\. At most 240 pages &#40;120 KiB&#41; fit
in this RAM pool\. The smaller link\-editor pool holds 208 pages\.
Remaining pages go to private V7\-backed files, including on 128 KiB\.
The X80 caller must have exclusive access to these compiler windows\.

Call farinit once for a group of stores\. faropen registers a unique
scratch path and a directory of one byte per logical page\. Writes
materialise pages sequentially\. The driver must catch PAGE\_ERROR and
close its stores on all return paths\. close65 removes the temporary
file\. Only reset the shared cursor after closing every store\.
x80/farbytes\.h adds byte ranges in a 32\-bit offset space with a single
512\-byte working page per arena\. The maximum is 255 pages per store\.
farbytes returns FAR\_NONE on failure\. farread and farwrite use bounded
ranges\. farrelease rewinds the byte cursor without returning frames
to other stores\. farend discards the data\. Page transfers use the
existing interrupt\-safe AUX gate\. Ordinary 16\-bit pointers cannot
address an object across banks\. These source\-level interfaces leave
the kernel, BRK heap, xmalloc and native libc ABI unchanged\.

## K&R compatibility

The native test suite compiles, links and runs each case on a fresh V7 image using Apple2js\. It checks program output\.

|Test cases                                         |Behavior checked                                                                                |
|---------------------------------------------------|------------------------------------------------------------------------------------------------|
|`arguments`, `register`, `recursion`, `functionptr`|Mixed K&R arguments, a register parameter, recursive factorial and an indirect call             |
|`global`, `index`, `matrix`, `initarray`           |Global state, indexed pointer access, a two-dimensional array and inferred array length         |
|`unsigned`, `long`, `float`, `double`              |Selected arithmetic and precision checks, including adding one to 16,777,216 in double precision|
|`union`, `bitfield`                                |Reading individual bytes of a word and updating packed fields                                   |
|`goto`, `switch`, `shortcircuit`, `macro`          |Branches, fall-through, conditional evaluation and macro expansion                              |
|`enum`                                             |Explicit integer literals and subsequent enumerator values                                      |
|`structcopy`                                       |Copying a packed record of the same type                                                        |
|`distance`, `pointer`                              |Pointer subtraction in elements                                                                 |
|`static`, `persist`                                |Local static storage across calls                                                               |

The bootstrap reads the original LR grammar from /lib/pcc\.tbl\. The
installed K&R passes include a checked, packed version of this table\.
Enumeration constants share the alias table\. General enum constant
expressions remain outside the test suite\. Passing the suite does
not establish full K&R language conformance\.

Floating\-point arithmetic targets normal finite values and zero\. The runtime truncates the mantissa and does not guarantee correct rounding or support for subnormals, infinities and NaNs\. `printf` lacks `%f` and `%ld`\. Simple typedefs share 16 entries\. Complex declarations, nested scope and indirect calls with wide arguments remain incompletely covered\.

The individual sources and execution logs are in `tests/kr-current/`\. The compiler source checks in `tests/kr_source.py` serve a different purpose\. They check declaration style, not program behavior\.

The additional cases exercise negative pointer differences, independently
initialized static variables, hexadecimal enumerators and odd\-sized records\.

```sh
python3 tests/kr-current/run.py "$deps" --banks 1 --full-copy
python3 tests/kr-current/run.py "$deps" --banks 64 --full-copy
python3 tests/kr-current/run.py "$deps" --cases-dir tests/kr-extra --full-copy
```

## Reproducible disk images

Run `./rebuild.sh` from the extracted source tree with Python, cc65 and sha256sum\. The script compares every byte of the rebuilt disk with the supplied image\.

The disk builder normalizes the ar65 member dates, ca65 assembly times
and source file modification times in the installed /lib/libx80\.a\.
The default epoch is 1767225600 &#40;2026\-01\-01 UTC&#41;\. Set SOURCE\_DATE\_EPOCH
to the same unsigned 32\-bit Unix time for both builds to override it\.

The normalizer rejects unknown ar65 archive and ca65 object layouts\. Host linker inputs remain unchanged\.
