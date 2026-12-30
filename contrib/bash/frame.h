#ifndef BASH_FRAME_H
#define BASH_FRAME_H
/* Les pointeurs restent valides quand le programme chargé à $8000 change.
 * Un index nul désigne une commande vide. */
typedef struct { u8 type,left,right,other; } Tree;
typedef struct {
    u8 mode,parsing,count,root,error;
    char **words;
    char *end,*limit;
    u8 *types;
    Tree *tree;
    char *functions;
    u8 launching;
    char aliases[5][64];
} BashFrame;
extern BashFrame bash;
extern char *bashPath, *bashVersion;
void bashContext(u8 op);
void reserveShell(u8 on);
u8 bashParse(void);
#endif
