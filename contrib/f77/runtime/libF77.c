/* Initial libF77 port: INTEGER*2 ABS and MOD. The operations follow
 * V7 h_abs.c and h_mod.c (upstream/V7, Caldera license), with a value
 * ABI suited to the native PCC. INT16_MIN ABS and divide by zero
 * remain undefined, as in the original integer routines. */
short f77abs(x)
short x;
{
    return x<0?-x:x;
}
short f77mod(a,b)
short a,b;
{
    return a%b;
}
