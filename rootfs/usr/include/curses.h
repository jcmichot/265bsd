/* Single-screen, immediate-mode curses for 2.65BSD. */
#define OK 0
#define ERR (-1)
#define LINES ttylines()
#define COLS ttycols()
#define stdscr 1
extern int initscr(),endwin(),move(),clear(),erase();
extern int addch(),addstr(),getch(),refresh(),ttylines(),ttycols();
