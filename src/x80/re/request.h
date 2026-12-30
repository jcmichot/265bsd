/* Mailbox in the last bytes of the resident entry page. */
typedef struct {
    char *patternText,*subject;
    u16 start,length;
    u8 continuation;
} Request;
#define request ((Request*)0x81f6)
extern u8 rx(void);
