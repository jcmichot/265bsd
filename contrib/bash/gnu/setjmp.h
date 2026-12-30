#ifndef BSD_MP_SETJMP_H
#define BSD_MP_SETJMP_H
/* The first five bytes match cc65. The final word identifies the
 * instruction window containing the saved continuation. */
typedef char jmp_buf[7];
int __fastcall__ mp_savejmp(jmp_buf env);
void __fastcall__ mp_restorejmp(jmp_buf env,int value) __attribute__((noreturn));
#define setjmp mp_savejmp
#define longjmp mp_restorejmp
#endif
