"""cc65 compatibility changes applied only to the extracted GNU tree."""
from pathlib import Path
import re
def edit(path,*changes):
    p=Path(path)
    text=p.read_text('latin1')
    for before,after in changes:
        text=text.replace(before,after)
    p.write_text(text,'latin1')

p=Path('unwind_prot.h')
p.write_text(re.sub(r'(#define unwind_protect_[a-z_]+)[ \t]+unwind_protect_var$',r'\1(X) unwind_protect_var(X)',p.read_text(),flags=re.M))
edit('alias.c',('elt->data = temp;', 'elt->data = (char *)temp;'))
edit('shell.c',('no_line_editing |= term &&','no_line_editing |= term != 0 &&'))
edit('bashline.c',('char *temp, buffer[256], name[256];','char *temp; static char buffer[256], name[256];'))
edit('lib/readline/text.c',('char str[1024+1];','static char str[1024+1];'))
edit('lib/sh/pathphys.c',('char tbuf[PATH_MAX+1], linkbuf[PATH_MAX+1];','char tbuf[PATH_MAX+1]; static char linkbuf[PATH_MAX+1];'))
edit('lib/sh/spell.c',('char guess[PATH_MAX + 1], best[PATH_MAX + 1];','char guess[PATH_MAX + 1]; static char best[PATH_MAX + 1];'))
edit('lib/readline/util.c',('int (f) (c) int c;', 'int f (int c)'))
edit('lib/readline/bind.c',('= bool_to_int (value)','= bool_to_int ((char *)value)'),('kname ? kname : "none"','kname ? (char *)kname : "none"'))
edit('lib/readline/terminal.c',('terminal_name ? terminal_name :','terminal_name ? (char *)terminal_name :'))
edit('locale.c',('value?value:""','(value ? (char *)value : "")'))
Path('builtins/pipesize.h').write_text('#define PIPESIZE 256\n')
names=['EXIT']+['SIG'+s for s in 'HUP INT QUIT ILL TRAP ABRT EMT FPE KILL BUS SEGV SYS PIPE ALRM TERM URG STOP CONT TSTP CHLD TTIN TTOU IO XCPU XFSZ VTALRM PROF WINCH INFO USR1 USR2'.split()]+['DEBUG','ERR']
Path('signames.h').write_text('char *signal_names[NSIG+3]={'+','.join('"'+s+'"' for s in names)+',0};\n')
edit('include/maxpath.h',('#if PATH_MAX < 1024','#if PATH_MAX < 155'))
edit('lib/sh/mailstat.c',('char dir[PATH_MAX * 2]', 'static char dir[PATH_MAX * 2]'))
edit('lib/readline/readline.h',('#if (defined (__STDC__) || defined (__cplusplus)) && defined (USE_VARARGS)', '#if defined (USE_VARARGS)'))
edit('lib/readline/rlprivate.h',('extern int (_rl_', 'extern int (_rl_'))
for file in ('lib/termcap/termcap.c','lib/termcap/tparam.c'):
    p=Path(file)
    p.write_text('#include <stdlib.h>\n#include <string.h>\n'+p.read_text('latin1'),'latin1')
# The target compiler has no floating type. Preserve decimal input for
# conversion in a separate formatter rather than truncating to an integer.
p=Path('builtins/printf.c')
s=p.read_text('latin1')
s=s[:s.index('#if defined (HAVE_LONG_DOUBLE)')] + '''extern int decimal_printf(const char *,const char *,int,int);
''' + s[s.index('static int asciicode'): ]
s=s[:s.index('floatmax_t p;')] + '''int printed;
                printed=decimal_printf(start,getstr(),have_fieldwidth?fieldwidth:0,
                                      have_precision?precision:-1);
                if(printed<0)PRETURN(EXECUTION_FAILURE);
                tw+=printed;
                ''' + s[s.index('break;',s.index('floatmax_t p;')):]
s=s[:s.index('static floatmax_t\ngetfloatmax')] + s[s.index('/* NO check is needed for garglist'):]
p.write_text(s,'latin1')
edit('lib/sh/mailstat.c',('*st = st_ret_last = st_ret;', 'memcpy(&st_ret_last,&st_ret,sizeof(st_ret));\n    memcpy(st,&st_ret,sizeof(st_ret));'))
edit('lib/sh/setlinebuf.c',('#include <stdio.h>', '#include <stdio.h>\nint setvbuf(FILE *,char *,int,unsigned);'))
edit('y.tab.c',('char t_string[PATH_MAX];','static char t_string[PATH_MAX];'))
for file in ('lib/termcap/termcap.c','lib/termcap/tparam.c'):
    p=Path(file)
    p.write_text(re.sub(r'^(?:extern )?char \*r?e?alloc \(\);|^(?:extern )?char \*malloc \(\);','',p.read_text('latin1'),flags=re.M),'latin1')
# Expand the macro exactly once, then emit the public function by name.
p=Path('lib/readline/util.c')
s=p.read_text('latin1')
s=re.sub(r'^FUNCTION_FOR_MACRO \((\w+)\)',lambda m:
         f'static int wrap{m[1]}(int c) {{return {m[1]}(c);}}\n'
         f'#undef {m[1]}\nint {m[1]}(int c) {{return wrap{m[1]}(c);}}',s,flags=re.M)
p.write_text(s,'latin1')
edit('lib/readline/terminal.c',('char PC, *BC, *UP;', 'extern char PC, *BC, *UP;'))
edit('pcomplete.h',('(1<<','(1UL<<'))
edit('pcomplete.c',('filter_stringlist (ret, cs->filterpat, word)', 'filter_stringlist (ret, cs->filterpat, (char *)word)'))
edit('pcomplib.c',('item->data = cs;', 'item->data = (char *)cs;'))
# 265BSD exposes descriptors 0 through 7. Save redirections above stderr.
edit('redir.c',('SHELL_FD_BASE\t10','SHELL_FD_BASE\t3'),('F_DUPFD, 10','F_DUPFD, 3'))

# Use the GNU heap-backed implementation. cc65's software stack grows
# downward, and a pair of 16-bit pointers needs four bytes.
edit('lib/malloc/alloca.c',('#define\tNULL\t0',
    '#include <stdlib.h>\n#define ALIGN_SIZE 4\n#define STACK_DIRECTION (-1)'),
    ('extern pointer xmalloc ();','extern pointer xmalloc (size_t);'))

# cc65 parses even the unreachable BSD call after the no-buffer return.
edit('lib/sh/setlinebuf.c',('  setlinebuf (stream);',
    '#if defined(HAVE_SETLINEBUF)\n  setlinebuf (stream);\n#endif'))

# cc65 passes just one word for a Bison union member used by value.
# Send the address of the four-byte ELEMENT and borrow it only for the
# duration of make_simple_command. Both callers are in y.tab.c.
edit('y.tab.c',('make_simple_command (yyvsp[0].element,',
                'make_simple_command (&yyvsp[0].element,'))
edit('make_cmd.h',('make_simple_command __P((ELEMENT,',
                   'make_simple_command __P((ELEMENT *,'))
edit('make_cmd.c',('     ELEMENT element;', '     ELEMENT *element;'),
     ('element.word','element->word'),('element.redirect','element->redirect'))

# cc65 otherwise discards parts of the fastcall argument as dead loads
# for a K&R declaration with an unspecified parameter list.
edit('externs.h',
     ('list_reverse ();','list_reverse (GENERIC_LIST *);'),
     ('list_length ();','list_length (void *);'),
     ('list_append ();','list_append (void *, void *);'))
edit('list.c',('list_length (list)\n     GENERIC_LIST *list;\n{',
              'list_length (arg)\n     void *arg;\n{\n  GENERIC_LIST *list = arg;'),
     ('list_append (head, tail)\n     GENERIC_LIST *head, *tail;\n{',
      'list_append (h, t)\n     void *h, *t;\n{\n  GENERIC_LIST *head = h, *tail = t;'))

# A drained string source can be popped before the next lexer call.
# There is no input device when st_none has no callback.
edit('y.tab.c',('  return (*(bash_input.getter)) ();',
    '  if (bash_input.type == st_none && !bash_input.getter) return EOF;\n  return (*(bash_input.getter)) ();'))
# Page zero contains CPU state. A disposed input source must never
# be dereferenced when deciding whether to parse another command.
edit('builtins/evalstring.c',('while (*(bash_input.location.string))',
    'while (bash_input.type == st_string && bash_input.location.string && *bash_input.location.string)'))

# cc65 needs the number and width of all cleanup arguments. Otherwise
# push0 overwrites AX when begin_unwind_frame tags a null callback.
edit('unwind_prot.h', ('extern void add_unwind_protect ();',
    '''extern void add_unwind_protect (Function *, char *);
#define add_unwind_protect(f,p) add_unwind_protect((Function *)(f),(char *)(p))
'''))
edit('unwind_prot.c', ('void\nadd_unwind_protect (cleanup, arg)',
    '#undef add_unwind_protect\nvoid\nadd_unwind_protect (cleanup, arg)'))

# shell_initialize is single-shot. A 256-byte local wraps the cc65
# software-stack offset and overwrites main's argv and arg_index.
edit('shell.c',('char hostname[256];','static char hostname[256];'))

# cc65 returns NULL for malloc(0). GNU callers require a freeable token.
edit('xmalloc.c',('temp = malloc (bytes);','temp = malloc (bytes ? bytes : 1);'),
     ('temp = pointer ? realloc (pointer, bytes) : malloc (bytes);',
      'if (!bytes) bytes = 1;\n  temp = pointer ? realloc (pointer, bytes) : malloc (bytes);'))

# cc65 accepts prototypes but does not advertise __STDC__. Without
# PARAMS it can omit the high byte of an argument passed in A/X.
edit('lib/readline/rlstdc.h',('#  if defined (__STDC__)', '#  if defined (__CC65__) || defined (__STDC__)'))

# apple80 has no termcap database. Use Readline's built-in defaults
# instead of allocating two database buffers before the failed lookup.
edit('lib/readline/terminal.c',('if (CUSTOM_REDISPLAY_FUNC())\n    {\n      tgetent_ret',
    'if (CUSTOM_REDISPLAY_FUNC() || strcmp (term, "apple80") == 0)\n    {\n      tgetent_ret'))

# apple80 emits individual control characters. Do not construct ANSI
# escape-prefix maps for a keyboard that does not generate them.
edit('lib/readline/readline.c', ('  bind_arrow_keys ();',
    '  if (!rl_terminal_name || strcmp (rl_terminal_name, "apple80"))\n    bind_arrow_keys ();'))
# Default descriptors already have static lifetime. Only the pointer
# vector needs to grow when applications register additional commands.
edit('lib/readline/funmap.c',('  for (i = 0; default_funmap[i].name; i++)\n    rl_add_funmap_entry (default_funmap[i].name, default_funmap[i].function);',
'''  funmap_size = funmap_entry + sizeof (default_funmap) / sizeof (FUNMAP);
  funmap = (FUNMAP **)xrealloc (funmap, funmap_size * sizeof (FUNMAP *));
  for (i = 0; default_funmap[i].name; i++)
    funmap[funmap_entry++] = &default_funmap[i];
  funmap[funmap_entry] = (FUNMAP *)NULL;'''))

# cc65 cannot pass a full termios structure by value. Keep the saved
# settings separate from the mutable copy used for the new mode.
edit('lib/readline/rltty.c',
     ('(int, TIOTYPE, TIOTYPE *)','(int, TIOTYPE *, TIOTYPE *)'),
     ('TIOTYPE oldtio, *tiop;', 'TIOTYPE *oldtio, *tiop;'),
     ('oldtio.', 'oldtio->'),
     ('prepare_terminal_settings (meta_flag, otio, &tio);',
      'prepare_terminal_settings (meta_flag, &otio, &tio);'))

# V7 directory names are limited to fourteen bytes.
edit('builtins/builtins.c',('/usr/lib/b205/grouping_braces','/usr/lib/b205/group_braces'))

# cc65 otherwise drops the unprototyped function designator in the
# last argument. Readline needs this callback when moving the cursor.
edit('lib/readline/tcap.h',('extern int tputs ();',
     'extern int tputs (const char *, int, int (*)(int));'))

# Reuse only the stock prompt on this single-user, fixed-version port.
# An arbitrary PS1 or PS2 must be expanded for every prompt.
edit('y.tab.c',('  char *temp_prompt;\n\n  if (!interactive)', '''  char *temp_prompt;
  static char *stock_prompt;

  if (!interactive)'''),
('''  temp_prompt = *prompt_string_pointer
\t\t\t? decode_prompt_string (*prompt_string_pointer)
\t\t\t: (char *)NULL;''', '''  if (prompt_string_pointer == &ps1_prompt && ps1_prompt &&
      strcmp (ps1_prompt, PPROMPT) == 0 &&
      strcmp (base_pathname (shell_name), "bash-2.05b") == 0)
    {
      if (!stock_prompt)
        stock_prompt = decode_prompt_string (ps1_prompt);
      temp_prompt = savestring (stock_prompt);
    }
  else
    temp_prompt = *prompt_string_pointer ?
        decode_prompt_string (*prompt_string_pointer) : (char *)NULL;'''))
# Reuse the private termios view, never leave raw mode active in Bash.
p=Path("lib/readline/rltty.c")
s=p.read_text("latin1")
a=s.index("rl_prep_terminal (meta_flag)")
b=s.index("  if (_rl_enable_keypad)",a)
part=s[a:b].replace("  TIOTYPE tio;", """  TIOTYPE tio;
  static TIOTYPE prepared;
  static int cached, saved_meta, saved_echo, saved_eof;""")
part=part.replace("  if (get_tty_settings (tty, &tio) < 0)", """  if (cached && saved_meta == meta_flag && !_rl_enable_keypad &&
      tty_select(tty, &prepared, 1))
    {
      readline_echoing_p = saved_echo;
      _rl_eof_char = saved_eof;
      goto tty_ready;
    }
  if (get_tty_settings (tty, &tio) < 0)""")
part=part.replace("  if (set_tty_settings (tty, &tio) < 0)", """  prepared = tio;
  saved_echo = readline_echoing_p;
  saved_eof = _rl_eof_char;
  saved_meta = meta_flag;
  cached = !_rl_enable_keypad && tty_select(tty, &prepared, 0);
  if (!cached && set_tty_settings (tty, &tio) < 0)""")
s=s[:a]+part+"tty_ready:\n"+s[b:]
s=s.replace("  if (set_tty_settings (tty, &otio) < 0)", "  if (!tty_select(tty, 0, 0) && set_tty_settings (tty, &otio) < 0)")
p.write_text("extern int tty_select(int, void *, int);\n"+s,"latin1")
edit('lib/readline/readline.c',('  FREE (rl_prompt);\n  rl_prompt = prompt ?', '''  if (rl_prompt && prompt && strcmp (rl_prompt, prompt) == 0)
    {
      rl_visible_prompt_length = rl_expand_prompt (rl_prompt);
      return 0;
    }
  FREE (rl_prompt);
  rl_prompt = prompt ?'''))

# The repeated-character path needs scratch space only while inserting.
p = __import__('pathlib').Path('lib/readline/text.c')
s = p.read_text('latin1')
a = s.index('static char str[1024+1];')
b = s.index('#endif',a)
s = s[:a]+s[a:b].replace('static char str[1024+1];','char *str = fastalloc(65);\n      if (!str) return 1;').replace('1024','64')+'      fastfree(str);\n'+s[b:]
p.write_text('extern char *fastalloc(unsigned);\nextern void fastfree(char *);\n'+s,'latin1')
p = __import__('pathlib').Path('lib/readline/input.c')
s = p.read_text('latin1').replace('static unsigned char ibuffer[512];','static unsigned ibuffer;').replace('sizeof (ibuffer) - 1','511')
s = s.replace('ibuffer[pop_index++]','far_get(ibuffer + pop_index++)')
for pos in ('pop_index','push_index++'):
    s = s.replace('ibuffer['+pos+'] = key;', 'if (!ibuffer) ibuffer = faralloc(512);\n      far_put(ibuffer + '+pos+', key);')
p.write_text('extern unsigned faralloc(unsigned);\nextern unsigned char far_get(unsigned);\nextern void far_put(unsigned,int);\n'+s,'latin1')

# Restrict raw line batching to an ordinary interactive emacs console.
d = Path('lib/readline/display.c')
d.write_text(d.read_text('latin1')+'\n'+(Path(__file__).parent/'quick.inc').read_text(),'latin1')
p = Path('lib/readline/readline.c')
s = p.read_text('latin1')
anchor = '      c = rl_read_key ();'
assert s.count(anchor) == 1
s = s.replace(anchor,anchor+'''
      if (c >= 32 && c < 127 && !rl_pending_input && !rl_executing_macro &&
          !rl_event_hook && !rl_explicit_arg && rl_numeric_arg == 1 &&
          rl_insert_mode == RL_IM_INSERT && rl_editing_mode == emacs_mode &&
          rl_point == rl_end && readline_echoing_p && !_rl_any_typein () &&
          rl_getc_function == rl_getc && rl_redisplay_function == rl_redisplay &&
          rl_terminal_name && strcmp(rl_terminal_name, "apple80") == 0 &&
          fileno(rl_instream) == 0 && isatty(0) && isatty(fileno(rl_outstream)) &&
          !RL_ISSTATE(RL_STATE_MACRODEF | RL_STATE_MACROINPUT))
        {
          c = quick_line(c, fileno(rl_outstream));
          if (quick_text[0])
            {
              /* Replay deletions to retain their GNU undo records. */
              char *run = quick_text;
              while (*run)
                {
                  char *stop = run;
                  while (*stop && *stop != 8 && stop-run < 20) ++stop;
                  if (stop != run)
                    {
                      char save = *stop;
                      *stop = 0;
                      rl_insert_text(run);
                      *stop = save;
                      rl_last_func = rl_insert;
                    }
                  if (*stop == 8)
                    {
                      --rl_point;
                      rl_delete_text(rl_point, rl_point+1);
                      rl_last_func = rl_rubout;
                      ++stop;
                    }
                  run = stop;
                }
              _rl_last_command_was_kill = 0;
            }
        }
''')
p.write_text('extern int quick_line(int,int);\nextern char quick_text[];\n'+s,'latin1')

# The existing cleanup owns a private list, even for literal commands.
p = Path('execute_cmd.c')
s = p.read_text('latin1')
pos = s.rindex('static int',0,s.index('execute_simple_command (simple_command,'))
s = s[:pos]+(Path(__file__).parent/'literal.inc').read_text()+'\n'+s[pos:]
s = s.replace('      fix_assignment_words (simple_command->words);\n      words = expand_words (simple_command->words);','''      if (!already_forked && !async && pipe_in == NO_PIPE &&
          pipe_out == NO_PIPE && literal_builtin(simple_command))
        words = copy_word_list(simple_command->words);
      else
        {
          fix_assignment_words (simple_command->words);
          words = expand_words (simple_command->words);
        }''')
assert '&& literal_builtin(simple_command)' in s
p.write_text(s,'latin1')
