/* V7 saves three words. Declare int env[JMP_WORDS] on this target. */
#define JMP_WORDS 3
extern int setjmp(),longjmp();
