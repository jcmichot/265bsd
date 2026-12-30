/* The gate owns $B000..B8FF. During SAVE its reply window holds a
 * descriptor, a sector at $BA00 and the return bridge at $BC00. */
typedef struct {
    Xapi *api;
    u16 mainFile,writer,index,guest,host,length;
    u8 inRAM,slot;
    u8 kind,*tags;
    void (*frames)(u16);
    void (*move)(u16);
    u16 dir,old;
    u16 address;
    u8 aux,text;
    char path[96];
    char *arg,*name;
    u16 *bounds;
    char *prefix,*verb;
    u16 *modules;
    u8 tail[80];  /* appended payload or new catalog name */
} SaveJob;
typedef char job_fits[257-sizeof(SaveJob)];
#define TXT_NEW 1
#define TXT_TRUNC 2
#define TXT_ADD 3
#define TXT_REMOVE 4
#define TXT_NAME 5
#define JOB ((SaveJob*)0xb900)
#define OVERLAY_SIZE 0x2cc0
#define BRIDGE ((u8*)0xbc00)
#define TXT_CHECK 6
