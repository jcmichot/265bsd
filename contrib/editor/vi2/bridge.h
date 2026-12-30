/* Mailbox shared by the LLVM editor and the system ABI adapter. */
#define ROW ((unsigned char *)0x8080)
#define BOX ((volatile Request *)0x80d0)
typedef struct {
    unsigned short address, count, reads, writes;
    unsigned long offset, size;
    unsigned short page, disk, swaps;
    unsigned char op, key, error, ram, result, banks, slots;
    unsigned short pairs, name;
} Request;
enum { KEY, SHOW, READ, SPILL, FETCH, CREATE, WRITE, COMMIT, ABORT, MODULE };

/* The last 128 virtual pages belong exclusively to the kill buffer. */
#define TEXT_PAGES 513u
#define CLIP_PAGES 128u
#define CAPACITY (513UL * 512UL)
#define MAXTEXT (CAPACITY - 512UL)
#define MAXCLIP (128UL * 512UL)

#define WINDOW 0xa800
#define MODSIZE (0xbc00 - WINDOW)
