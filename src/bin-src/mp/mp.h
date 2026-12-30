#ifndef BSD65_MP_H
#define BSD65_MP_H
/* Banked code is read-only. Keep mutable state and call gates resident. */
extern unsigned char __fastcall__ mpmap(unsigned char bank);
extern unsigned char __fastcall__ mpmap16(unsigned bank);
extern unsigned char mpfork(void),mpwait(void),mpexec(void);
extern void mpyield(void);
#endif
