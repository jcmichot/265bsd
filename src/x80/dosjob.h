/* The foreground loader preserves the command-line page across overlays. */
typedef struct {
    char empty;
    u8 slot;
    u16 old,source;
    char name[15],value[224];
} DosJob;
#define DOSJOB ((DosJob*)0x7100)
