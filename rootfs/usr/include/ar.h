#define ARMAG 0177545
/* Two-word quantities are stored high word first in V7 archives. */
struct ar_hdr {
    char ar_name[14];
    int ar_date[2];
    char ar_uid,ar_gid;
    int ar_mode,ar_size[2];
};
