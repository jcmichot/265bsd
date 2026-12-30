# Experimental PCC ANSI front end for 2.65BSD

This directory contains the X80 TRANSLATION-C89 checkpoint of PCC ANSI
0.9. The host builds the compiler with cc65. The compiler, assembler,
linker and output programs run on the 65C02.

## Compiling a program

Use a typed parameter list and a prototype to exercise the ANSI parser.

```c
int add(int, int);

int add(int a, int b)
{
    return a + b;
}

int main(void)
{
    if (add(20, 22) == 42)
        puts("OK");
    return 0;
}
```

Save the source as `adder.c` and run the following commands at the shell.

```sh
cc -ansi -o adder adder.c
adder
cc -ansi -32 -o adder32 adder.c
file adder32
adder32
```

The internal driver is `/lib/cca`. It accepts `-E` for preprocessed
source, `-S` for assembler source, `-c` for an object file and `-32`
to link a BRK32 executable. Compile separate translation units one at
a time. The K&R and ANSI passes share the object format and calling
convention. Use matching declarations on both sides of each call.

```sh
/bin/pcc -c krfun.c
cc -ansi -c ansimain.c
/bin/pcc -o both ansimain.o krfun.o
```

The ANSI preprocessor defines `__PCC_ANSI__`. Angle-bracket includes
search `/usr/include/ansi` first for the port's `limits.h`, `stddef.h`
and `stdarg.h`, then `/usr/include`. Quoted includes resolve relative
to the source file.

## Layout and constraints

The build script stages a private tree under `out/ansi`. It shares the
system X80 ABI, allocator headers and startup code. The checked-in
grammar and `pcc.tbl` are paired. The host generates a fast reduction
table and interleaves parser lookups for the installed `/lib/pca.tbl`.
The original K&R table remains separate.

All twelve executables use classic X80 at $8000 and rely on scratch
areas at $0A00 and $7100. The parser and code generators load seven
raw code pages on demand. Source, signatures and intermediate records
use available RAMWorks frames and spill to temporary files. The 128 KiB
configuration uses the disk fallback. Run a single foreground compiler
at a time because the toolchains share assembler and linker temporaries.

C89 support remains partial. In particular, complex declarators,
aggregate initializers, macro rescanning and some conversions have
known limitations. The ABI uses 16-bit integers and pointers, 32-bit
longs and a 64-bit double. Variadic arguments support single-word
values only. The preprocessor uses a 512-byte logical line buffer.

## Native checks

Run these commands from the repository root with the Apple2js test
dependencies in the directory named by `deps`. The test writes to a
temporary copy of the image. Use `--direct` to call the internal driver
when testing the passes separately from the language selector.

```sh
for n in 1 7 31; do
    python3 ports/ansi/test.py 265bsd-02716.po "$deps" "$n" --full
done
```

The tests cover prototypes, private headers, mixed K&R and ANSI object
linking, BRK32 output, trigraphs, line splicing, adjacent strings,
literal widths, narrow varargs, negative diagnostics and fsck.
