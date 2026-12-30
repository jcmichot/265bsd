/* Partial limits for the current 8/16-bit PCC 65C02 types.
 * The signed-char type and unsigned-long literal suffixes are not yet
 * implemented to C89 semantics; do not advertise those limits. */
#ifndef PCC_LIMITS_H
#define PCC_LIMITS_H
#define CHAR_BIT 8
#define CHAR_MIN 0
#define CHAR_MAX 255
#define UCHAR_MAX 255
#define INT_MIN (-32767-1)
#define INT_MAX 32767
#define UINT_MAX 65535
#define SHRT_MIN INT_MIN
#define SHRT_MAX INT_MAX
#define USHRT_MAX UINT_MAX
#endif
