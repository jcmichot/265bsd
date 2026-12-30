/* Native append loop for apple80. Keep the display shadow synchronized.
 * GNU commits the run to its line and undo list before handling the
 * first non-literal key. No read-ahead past that key. */
extern unsigned char __fastcall__ brk65(unsigned char);
extern volatile unsigned char caught[];
char quick_text[80];
#define QFD (*(volatile unsigned char *)0x9f04)
#define QLEN (*(volatile unsigned char *)0x9f05)
#define QDATA ((volatile unsigned char *)0x9f80)
int quick_line(int c, int fd)
{
    int n = 0, used = 0, col = _rl_last_c_pos;
    quick_text[0] = 0;
    if (_rl_vis_botlin || !visible_line || !vis_lbreaks || col < 0 ||
        col >= line_size-80 || visible_line[col] || wrap_offset ||
        _rl_screenwidth < 2 || _rl_screenwidth > 80)
        return c;
    while (c >= 0 && c < 128 && used < 79 && !caught[0] && _rl_keymap[c].type == ISFUNC) {
        QFD = fd;
        if (c >= 32 && c < 127 && _rl_keymap[c].function == rl_insert &&
            col+1 < _rl_screenwidth && n < 79) {
            QLEN = 1;
            QDATA[0] = c;
            if (brk65(4) != 1) break;
            quick_text[used++] = c;
            ++n;
            visible_line[col++] = c;
        } else if ((c == 8 || c == 127) && n && _rl_keymap[c].function == rl_rubout) {
            QLEN = 3;
            QDATA[0] = QDATA[2] = 8;
            QDATA[1] = ' ';
            if (brk65(4) != 3) break;
            quick_text[used++] = 8;
            --n;
            --col;
        } else break;
        visible_line[col] = 0;
        vis_lbreaks[1] = _rl_last_c_pos = col;
        QFD = 0;
        QLEN = 1;
        if (brk65(3) != 1) { c = EOF; break; }
        c = QDATA[0];
    }
    quick_text[used] = 0;
    return c;
}
