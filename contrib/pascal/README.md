# Pascal on 2.65BSD

The Pascal X80 WIP10 port runs on the 65C02 with 128 KiB. It implements
a subset of Berkeley Pascal. Its classic parser uses productions from
the August 1977 UCB grammar by Charles Haley and Bill Joy.

## First programs

    cd /usr/local/pascal
    pc -o /tmp/demo xmix.p
    /tmp/demo
    pix hello.p
    pxp profile.p

The first program prints 70009. It combines pointers, sets, a variant
record, a nested procedure and a VAR parameter. The second prints a
greeting and Result = 42. The last reports statement counts.

Use pc to keep the executable, pix to compile and run, and pxp to
profile classic programs. See man pc, man pix and man pxp. Output names
must be unused. Paths may contain ASCII letters, digits, dot, slash,
underscore and hyphen, up to 45 bytes with 14-byte V7 components.

The drivers run make recipes from /lib. One job at a time owns
/tmp/pcjob. Each compiler pass exits before the next starts. Failed jobs
leave files for inspection. Once the job has stopped, /lib/pasclean
removes known intermediate files. Then use rmdir /tmp/pcjob and check
whether a failed pix or pxp left /tmp/pxrun.

## Selecting a model

- The default driver examines declarations and keywords. It does not
  infer widths from literal values.
- Use -s for the classic 16-bit integer model. Try pc -s full.p for
  an array of 32767 short integers. pxp requires the classic grammar.
- Use -w or the {$wide} directive for numeric programs. INTEGER,
  INTEGER32, LONGINT and SINGLE take four bytes, REAL and DOUBLE eight.
  Try pix -w numforce.p for a multiplication yielding 120000.
- Sets, pointers, variant records and nested routines select the extended
  numeric passes unless -s is used. Combining these extensions with typed
  files in the same source is unsupported.

Use the same model to write and read binary data. FILE OF INTEGER uses
two bytes per component in classic mode and four in numeric mode.
The format has no header. REWRITE truncates the named file. numfile.p
demonstrates typed I/O. numshort.p tests a deliberately truncated input.

## Compiler and runtime

The classic chain normalizes declarations and control flow, parses and
binds names, then emits K&R C. Numeric passes assign offsets to data
and frames, emit C and add runtime wrappers. Native PCC and ld -X
produce a 65C02 executable. The Pascal runtime must start at $8003
after the three-byte jump. Programs must fit the classic 16 KiB X80
window including runtime code, static data and BSS.

A paged arena provides 32767 words shared by data, frames, temporaries
and heap. It uses fastalloc locally and faralloc for RAMWorks pages
or V7 storage. Additional RAM reduces paging without changing the
logical limit. Keep /tmp writable.

The numeric path supports up to 12 routines with eight parameters
each. Named sets cover elements 0 through 255. Variant records share
storage without checking the active branch. Pointer type checking is
partial. Freed aliases cannot be recognized after block reuse. Only
four global typed file channels are available. PCC expression limits
and the 65C02 stack still apply. The collection includes negative
tests such as wrong.p, xfreed.p and numedge.p.

## 0.27.25 code generation

Classic pc and pix link /lib/poutput.o. The profiler links /lib/pprof.o
instead. Both are native PCC objects. Use the following from the source
root to check them on a private disk. Add --update after editing output.c
or profile.c, then run sh rebuild.sh to install the refreshed objects.

    python3 ports/pascal/precompile.py DEPS 265bsd-02726.po

Classic programs without subroutines and with up to 12 global slots can
use direct 16-bit variables. Up to 32 array words per such program can
use inline storage. Other arrays retain runtime storage. Dynamic indices
remain checked. Use pc -s to request the classic representation explicitly.
Use pc -w for wide arithmetic or the {$wide} source directive.
The pasgen and pasxgen passes use extended X80 and still run at 128 KiB.

## 0.27.26 runtime

A 128-byte directory maps logical pages to compact RAMWorks or V7
backing slots. Reading a fresh page returns zeroes. Only eviction
of a dirty page allocates backing. The last cached page is private
and is discarded at process exit. The first 512-byte buffer at
$BE00 is above the local arena. If the image ends at or below $B800,
a second buffer at $BC00 retains the previous page. At least 1 KiB of
near storage remains in that configuration. Entries swap by pointer.
Numeric transfers use contiguous copies inside one validated span.
Cross-page values use checked word operations. The 32767-word
logical limit and the 16 KiB executable window are unchanged.
Recompile existing Pascal programs to link the updated runtime.

## Compilation in 0.27.27

The X80 passes chain directly through the monitor. Short intermediate
streams use a shared auxiliary memory buffer. Larger streams spill to
/tmp/pcjob. Only spilled files are available for inspection after failure.
Simple programs skip layout work. The linker selects text and integer
output helpers from /lib/pprint.a. Run precompile.py to verify the objects.
