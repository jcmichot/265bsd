/* 16-bit V7/65C02 address space: sizes unsigned, differences signed. */
#ifndef PCC_STDDEF_H
#define PCC_STDDEF_H
typedef unsigned int size_t;
typedef int ptrdiff_t;
#ifndef NULL
#define NULL 0
#endif
#endif
