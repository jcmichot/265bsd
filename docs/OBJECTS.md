# Object format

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
