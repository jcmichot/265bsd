/* a.out 0407 non exécutable. Les sections sont contiguës sur ce port.
 * Les références absolues, basses et hautes conservent leur additif. */
#define OBJ65 128
#define CRT65 256
/* The symbol trailer consumes six bytes in a 16-bit field.
 * kind bits 0..1 select word, low or high. Bits 2..7 extend index. */
#define MAXSYM 4095u
#define MAXREL 10922u
typedef struct {u16 value;char type,name[13];} Name65;
typedef struct {u16 pos;u8 kind,index;u16 add;} Rel65;
#define names65 ((Name65*)0x7100)
#define SAME(a,b) (!strcmp(a,b))
