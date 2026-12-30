/* Derived from GNU nano 1.0.9, Chris Allegretta, GPL-2.0-or-later. */
#define NANO_SMALL 1
#define DISABLE_TABCOMP 1
#define DISABLE_SPELLER 1
#define DISABLE_HELP 1
#define DISABLE_JUSTIFY 1
#define DISABLE_BROWSER 1
static int do_home(void)
{
    UNSET(KEEP_CUTBUFFER);
    current_x = 0;
    placewewant = 0;
    update_line(current, current_x);
    return 1;
}

static int do_end(void)
{
    UNSET(KEEP_CUTBUFFER);
    current_x = end-start;
    placewewant = xplustabs();
    update_line(current, current_x);

    return 1;
}

static int do_right(void)
{
    if (current_x < end-start) {
	current_x++;
    } else {
	if (do_down())
	    current_x = 0;
    }

    placewewant = xplustabs();
    update_cursor();
    update_line(current, current_x);
    UNSET(KEEP_CUTBUFFER);
    check_statblank();
    return 1;
}

static int do_left(void)
{
    if (current_x > 0)
	current_x--;
    else if (start != 0) {
	placewewant = 0;
	current_x = previous_width();
	do_up();
    }
    placewewant = xplustabs();

    update_cursor();
    update_line(current, current_x);
    UNSET(KEEP_CUTBUFFER);
    check_statblank();
    return 1;
}

static int do_tab(void)
{
    do_char('\t');
    return 1;
}

static int do_enter_void(void)
{
    return do_enter(current);
}

static int do_exit(void)
{
    int i;

    if (!ISSET(MODIFIED))
	finish(0);

    if (ISSET(TEMP_OPT)) {
	i = 1;
    } else {
	i =
	    do_yesno(0, 0,
		     _
		     ("Save edits? y/n "));
    }

#ifdef DEBUG
    dump_buffer(fileage);
#endif

    if (i == 1) {
	if (do_writeout(filename, 1) > 0)
	    finish(0);
    } else if (i == 0)
	finish(0);
    else
	statusbar(_("Cancelled"));

    display_main_list();
    return 1;
}

static int do_writeout_void(void)
{
    return do_writeout(filename, 0);
}

static int do_gotoline_void(void)
{
    return do_gotoline(0);
}
