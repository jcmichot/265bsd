#ifndef MP_DATA_H
#define MP_DATA_H
/* The caller holds a window pointer only until the next lookup. */
unsigned data_init(unsigned first_bank);
unsigned char *data_page(unsigned address,unsigned char writing);
int data_flush(void);
int data_close(void);
#endif
