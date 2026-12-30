#ifndef BSD65_EXEC_H
#define BSD65_EXEC_H
/* Huit mots little-endian. Les tailles ne comprennent pas l'en-tête.
 * Une image impure utilise la même fenêtre pour les données et le texte. */
typedef struct {
    u16 magic,codeSize,data,bss,syms,entry,reloc,flags;
} Exec;
#define OMAGIC 0407
#define A_AUTO 2048
#define A_PROC 1
#define A_RELOC 2 /* AUX-safe BRK. Apply fixups only if reloc != 0. */
#define A_CALL 4
#define A_BANKED 512
#define A_MULTI 1024
#define A_NET 8
#define A_SHELL 16
#define A_VM 32
/* Experimental scheduled 0407 trailer at sizeof(Exec)+codeSize+data.
 * Existing Exec stays 16 bytes. Check the signature before reading.
 * All on-disk integers are little-endian. No implicit C padding. */
#define R65_STUB_SIGNATURE "R65A"
/* R65B puts the descriptor after the optional X80 prefix. syms spans
 * all scheduled metadata, payload and optional supervisor. reloc spans
 * only the trailing MP1 pages. The loader fixes addresses in MAIN. */
#define R65_SIGNATURE "R65B"
#define R65_META_SIZE 18
#define R65_FIX_SIZE 5
#define R65_LOW 0x20
#define R65_HIGH 0x40
#define R65_WORD 0x80
typedef struct {
    char signature[4];
    u16 text, data, bss, zp, heapMin, stackMin, count;
} ExecMemory;
/* Each fixup is offset:u16, kind:u8, addend:u16. The addend of a
 * HIGH byte includes the original low byte for carry propagation. */
#endif
