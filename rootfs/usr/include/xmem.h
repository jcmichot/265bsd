/* Extended storage. Sizes and offsets use two unsigned words, low first.
 * xmalloc(low, high) returns a process-local handle or zero.
 * xread/xwrite(handle, buffer, count, offsetLow, offsetHigh).
 * xram(handle) counts RAM-backed 8192-byte extents. */
extern int xmalloc(), xfree(), xread(), xwrite(), xram();
/* As xmalloc, but fail atomically if any extent would use swap. */
extern int xmallocram();
