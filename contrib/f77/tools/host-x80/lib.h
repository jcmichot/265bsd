/* Host-only test double for the subset of the foreground X80 ABI used
 * by the Fortran passes. Never include it in a target build. */
#ifndef F77_MOCK_LIB_H
#define F77_MOCK_LIB_H
#include <stdint.h>
#include <stdlib.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#define REGULAR 0100000
typedef struct {
    u16 (*find)(const char *);
    unsigned long (*size)(u16);
    unsigned int (*mode)(u16);
    unsigned int (*read)(u16,unsigned long,void*,unsigned int);
    unsigned int (*write)(u16,unsigned long,const void*,unsigned int);
    u16 (*create)(const char*,int);
    int (*unlink)(const char*,int);
} MockVolume;
typedef struct {u8 bankmap[16];} MockMonitor;
typedef struct {
    MockVolume **volume;
    u16 (*save)(char*,const void*,unsigned int,int);
    u8 *banks;
    MockMonitor *monitor;
    void (*aux)(u8,u8,u8,void*);
    int (*link)(char*,char*);
} MockOs;
extern MockOs *os;
#define vol (*os->volume)
void puts80(const char*);
int program(int,char**);
#endif
