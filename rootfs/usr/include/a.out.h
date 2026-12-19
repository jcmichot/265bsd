/* V7 0407, BSD65 relocation length and flags occupy the final words. */
#define A_MAGIC1 0407
struct exec {
    int a_magic,a_text,a_data,a_bss;
    int a_syms,a_entry,a_reloc,a_flag;
};
#define A_MULTI 1024
