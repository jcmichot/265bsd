#ifndef PCC_STDARG_H
#define PCC_STDARG_H
/* PCC 65C02 narrow ABI only: all unnamed arguments occupy one word.
 * __vastart knows whether the last named parameter is saved AX or
 * a word above the return address. Wide variadic arguments are not
 * supported. Use va_arg for narrow scalar types only. */
typedef char *va_list;
#define va_start(ap,last) __vastart(ap,last)
#define va_arg(ap,type) (*(type *)((ap=(ap+2))-2))
#define va_end(ap) ((void)0)
#endif
