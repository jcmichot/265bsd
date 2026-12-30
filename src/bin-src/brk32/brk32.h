#ifndef BSD65_BRK32_H
#define BSD65_BRK32_H
/* Cross-built applications. Include stdlib.h for the normal heap API.
 * The application must keep its own overlay number for nested calls. */
#include "mp.h"
void *sbrk(int delta);
int brk(void *address);
int fork(void);
int execve(const char *path, char *const argv[], char *const envp[]);
int overlay(unsigned index);
#endif
