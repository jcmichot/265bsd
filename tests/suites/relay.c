/* The wide loader reuses $7500. Preserve the short assembly length in
 * the unused last byte after the at-most-255-byte buffer, before switching.
 * Chaining occurs after return, when the old X80 stack has unwound. */
#include "abi.h"
u8 entry(Xapi *api)
{
    REG(0x0fff)=REG(0x7500);
    api->command="/lib/as20";
    api->monitor->m->refresh=7;
    return 0;
}
