"""Cross-build selected GNU Bash control-flow routines against compact trees."""
from pathlib import Path
import re
import tarfile
import hashlib

archive = Path("contrib/bash-2.05b.tar.gz")
assert hashlib.sha256(archive.read_bytes()).hexdigest() == "ba03d412998cc54bd0b0f2d6c32100967d3137098affdc2d32e6e7c11b163fe4"
with tarfile.open(archive) as tar:
    source = tar.extractfile("bash-2.05b/execute_cmd.c").read().decode("latin1")

def body(name):
    function = source.split("\n"+name+" (",1)[1]
    return function.split("\n{",1)[1].split("\n}",1)[0]

def adapt(text):
    # The target uses byte indices instead of pointers. Shell exit, return,
    # errors and interrupts share a non-local control code on this target.
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"\s*if \([^\n]*CMD_IGNORE_RETURN[^\n]*\)\s*[^;]+;", "", text)
    text = re.sub(r"\s*\w+->test->flags [^;]+;", "", text)
    for old,new in [
        ("execute_command (", "eval("), ("EXECUTION_SUCCESS","0"),
        ("while_command->test","t->left"), ("while_command->action","t->right"),
        ("if_command->test","t->left"), ("if_command->true_case","t->right"),
        ("if_command->false_case","t->other"), ("CMD_WHILE","TWH"),
        ("CMD_UNTIL","TUN"), ("loop_level","loops"),
        ("if (breaking)", "if (flow == 1)"), ("breaking--","flow=0"),
        ("if (continuing)", "if (flow == 2)"), ("continuing--","flow=0"),
        ("int return_value","u8 return_value"), ("REAP ();",""),
        ("command->value.Connection->first","t->left"),
        ("command->value.Connection->second","t->right"),
        ("command->value.Connection->connector","t->type"),
        ("AND_AND","TAND"), ("OR_OR","TORF")
    ]:
        text=text.replace(old,new)
    return '\n'.join(line.rstrip().expandtabs(8) for line in text.splitlines() if line.strip())

condition = adapt(body("execute_if_command")).replace("QUIT;", "if (flow || err) return return_value;")
loop = adapt(body("execute_while_or_until")).replace("QUIT;", "if (err || flow == 3) break;")
connection = body("execute_connection").split("case OR_OR:",1)[1]
connection = connection[connection.index("exec_result = execute_command ("):].split("break;",1)[0]
connection = adapt(connection).replace("QUIT;", "if (flow || err) return exec_result;")
connection = re.sub(r"if \(ignore_return[^;]*;", "", connection)
Path("out/executor.inc").write_text(source.split('#include',1)[0]+f"""
/* 265BSD adapter for synchronous nodes. eval dispatches tree indices. */
static u8 execute_if_command(Tree *t) {{
{condition}
}}
static u8 execute_while_or_until(Tree *t, u8 type) {{
{loop}
}}
static u8 execute_connection(Tree *t) {{
    u8 exec_result;
{connection}
    return exec_result;
}}
""")

# GNU subst.c removes matching prefixes/suffixes in four different orders.
# Inputs are mutable shell cells. Copy a truncated suffix result before
# restoring its delimiter, otherwise return a view into the unmodified cell.
with tarfile.open(archive) as tar:
    source = tar.extractfile("bash-2.05b/subst.c").read().decode("latin1")
pattern = body("remove_pattern")
pattern = pattern.replace("register int len;", "u8 len;").replace("register char", "char")
pattern = pattern.replace("STRLEN", "strlen").replace("NULL", "0")
pattern = re.sub(r"strmatch \(pattern, (p|param), FNMATCH_EXTFLAG\) != FNM_NOMATCH",r"matches(pattern, \1)",pattern)
pattern = pattern.replace("ret = savestring (param);","ret = strcpy(saved,param);")
pattern = pattern.replace("savestring (param)", "param").replace("savestring (p)", "p")
pattern=pattern.replace("if (param == 0", "if(param && strlen(param)>154){err=1;return 0;}\n  if (param == 0")
Path("out/pattern.inc").write_text(source.split('#include',1)[0].split('#if')[0]+"""
enum { RP_SHORT_LEFT, RP_LONG_LEFT, RP_SHORT_RIGHT, RP_LONG_RIGHT };
static char *remove_pattern(char *param,char *pattern,u8 op) {
"""+pattern+"\n}\n")
