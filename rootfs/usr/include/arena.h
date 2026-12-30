/* Native PCC. Pass a separate int state[3] and writable byte buffer.
 * fastinit(state, buffer, bytes) and fastrelease(state, mark) return
 * 1 on success. fastalloc(state, bytes) returns NULL on exhaustion.
 * A mark is a pointer returned by fastmark(state). */
extern int fastinit(),fastrelease();
extern char *fastalloc(), *fastmark();
/* BRK processes. faralloc(low, high) returns a handle, zero on failure.
 * farread/farwrite(handle, buffer, count, offsetLow, offsetHigh).
 * farfree(handle) returns zero on success. */
extern int faralloc(),farread(),farwrite(),farfree(),farram();
