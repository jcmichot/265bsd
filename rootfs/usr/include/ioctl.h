/* Native tty ABI. Pixel dimensions are unknown on text displays. */
#define TIOCGWINSZ 0x7468
struct winsize {
    unsigned ws_row, ws_col, ws_xpixel, ws_ypixel;
};
extern int ioctl();
