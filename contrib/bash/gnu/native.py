"""Keep callback identities stable while placing leaf bodies in native 65C02 segments."""
import re
resident = set('_quick_line _signal_is_ignored _signal_is_trapped _using_history _hash_string _rl_on_new_line __rl_init_line_state __rl_any_typein _ibuffer_space _shell_control_structure _builtin_status _reserved_word_acceptable _shell_ungetc _yy_string_get _yy_string_unget'.split())
overlay = set('_rl_beg_of_line _rl_end_of_line __rl_fix_point __rl_set_mark_at_pos _rl_set_keyboard_input_timeout _rl_execute_next _rl_clear_pending_input _rl_save_prompt _time_command_acceptable _executing_line_number'.split())

def split(files):
    extra = {}
    seen = set()
    for unit, lines in files.items():
        tail = []
        def extract(m):
            name = m[2]
            if name not in resident | overlay:
                return m[0]
            assert name not in seen and 'jmpvec' not in m[3] and 'callax' not in m[3],name
            seen.add(name)
            area = 'FASTOV' if name in overlay else 'NEAR'
            body = re.sub(r'\.segment\s+"CODE"', '',m[3])
            if name in resident: tail.append(f'.export local{name}')
            tail.extend([f'.segment "{area}"',f'.proc local{name}: near',body,'.endproc'])
            if name in overlay:
                tail.extend(['.import ovpage: absolute','.segment "NEAR"',f'gate{name}: jsr mp_call',f'.word ovpage,local{name}',' rts'])
            entry = ('gate' if name in overlay else 'local') + name
            return m[1]+'\n.segment "CODE"\n jsr '+entry+'\n rts\n.endproc'
        files[unit] = re.sub(r'(\.proc\s+(\w+): near)(.*?)\.endproc',extract,'\n'.join(lines),flags=re.S).splitlines()
        extra[unit] = '\n'.join(tail)+'\n'
    assert seen == resident | overlay, seen ^ (resident | overlay)
    return extra

# These functions can address guest globals and the software stack directly.
# Keep exported GNU callback ordinals for function-pointer consumers.
resident.update("""
    _tcgetattr _tcsetattr _prepare_terminal_settings _get_tty_settings _set_tty_settings
    _rl_maybe_set_sighandler _rl_set_sighandler _sigprocmask
    _literal_builtin _builtin_address_internal _find_shell_builtin
    _hash_search _hash_lookup _var_lookup _find_function
    _make_word_list _sigaction _bind_lastarg _yylex _yymemcpy
""".split())

def native_calls(unit,text,target,starts,banks):
    """Emit a tail gate only for calls leaving the resident code."""
    gates={}
    def redirect(m):
        op,name=m.groups()
        if name in resident:
            return op+' local'+name
        index=target(unit,name)
        if index is None:
            return m[0]
        label='toGNU'+str(index)
        gates[label]=f'{label}: jsr mp_call\n .word {banks[starts[index]]},G{index}\n rts\n'
        return op+' '+label
    text=re.sub(r'\b(jsr|jmp)\s+(_\w+)',redirect,text)
    if gates:
        text+='\n.segment "NEAR"\n'+''.join(gates.values())
    return text

# Extend the native interactive overlay. The GNU interpreter and parser
# still handle the full grammar and perform ordinary variable expansion.
interactive = set("""
    _find_reserved_word _token_is_assignment _token_is_ident _get_current_prompt_level
    _find_tempenv_variable _fix_assignment_words _find_special_builtin _builtin_address
""".split())
resident.difference_update(interactive)
overlay.update(interactive)
resident.add('_tty_select')
