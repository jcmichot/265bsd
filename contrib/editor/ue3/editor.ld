__rc0 = 128;
ENTRY(engine)
INCLUDE imag-regs.ld
__do_init_stack = 0;
__do_zero_bss = 0;
__do_copy_data = 0;
service = 0x7003;
MEMORY { ram : ORIGIN = 0x8100, LENGTH = 0x3f00 }
SECTIONS {
 .text : { KEEP(*(.first)) *(.text*) *(.rodata*) *(.data*) } >ram
 .bss (NOLOAD) : { *(.bss*) *(.noinit*) } >ram
 _BSS_RUN__ = .;
 _BSS_SIZE__ = 0;
 ASSERT(. <= 0xba00, "Editor overflow")
}
OUTPUT_FORMAT { TRIM(ram) }
