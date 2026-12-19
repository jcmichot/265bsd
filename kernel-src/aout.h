#ifndef BSD65_EXEC_H
#define BSD65_EXEC_H
/* Huit mots little-endian. Les tailles ne comprennent pas l'en-tête.
 * Une image impure utilise la même fenêtre pour les données et le texte. */
typedef struct {
    u16 magic,codeSize,data,bss,syms,entry,reloc,flags;
} Exec;
#define OMAGIC 0407
#define A_PROC 1
#define A_RELOC 2
#define A_CALL 4
#define A_BANKED 512
#define A_MULTI 1024
#define A_NET 8
#define A_SHELL 16
#define A_VM 32
#endif
