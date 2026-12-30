/* V7, noms fixes. Les comparaisons s'arrêtent au premier NUL. */
typedef unsigned char u8;
typedef unsigned int u16;
extern u8 leaf[];
extern u16 parent;
u8 reservedNet(void){
    return parent==2 && leaf[0]=='n' && leaf[1]=='e' && leaf[2]=='t' && !leaf[3];
}
/* Le pont a déjà stocké l'inode et pointe sur le champ nom de 14 octets. */
void entry(u8 *name){
    u8 i=0;
    for(;i<14 && leaf[i];i++)name[i]=leaf[i];
    for(;i<14;i++)name[i]=0;
}
