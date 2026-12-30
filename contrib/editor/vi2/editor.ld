__rc0 = 128;
ENTRY(engine)
INCLUDE imag-regs.ld
__do_init_stack = 0;
__do_zero_bss = 0;
__do_copy_data = 0;
service = 0x7003;
MEMORY {
 ram : ORIGIN = 0x8100, LENGTH = 0x2700
 init : ORIGIN = 0xa800, LENGTH = 0x1400
 blk : ORIGIN = 0xa800, LENGTH = 0x1400
 rex : ORIGIN = 0xa800, LENGTH = 0x1400
 cmds : ORIGIN = 0xa800, LENGTH = 0x1400
}
SECTIONS {
 .init : { KEEP(*(.init)) *(.text.fastinit) *(.text.fastalloc) } >init
 .text : { KEEP(*(.first)) *(.text*) *(.rodata*) *(.data*) } >ram
 .bss (NOLOAD) : { *(.bss*) *(.noinit*) } >ram
 _BSS_RUN__ = 0xbc00;

 .blocks : { KEEP(*(.blocks)) } >blk
 .regex : { KEEP(*(.regex)) KEEP(*(.regexdata)) } >rex
 reSize = SIZEOF(.regex);
 .commands : { KEEP(*(.commands)) } >cmds
 blkSize = SIZEOF(.blocks);
 exSize = SIZEOF(.commands);
 _BSS_SIZE__ = 0;
 ASSERT(. <= 0xbc00, "Editor overflow")
}
OUTPUT_FORMAT { FULL(ram) TRIM(init) }
