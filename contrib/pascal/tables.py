"""Extract selected pi productions, dropping PDP-11 actions and recovery.
Lark handles LALR construction on the build host. Number by BFS to keep
generated data stable across Python hash seeds."""

import re
from pathlib import Path
from lark import Lark
from lark.parsers.lalr_analysis import Shift

source = Path("upstream/pas.y").read_text()
tokens = ["EOF", "YID", "YINT", "YSTRING", "YPROG", "YBEGIN", "YEND", "YVAR"]
punct = "();.,:=+-*[]<>"
tokens += list("LP RP SEMI DOT COMMA COLON EQ PLUS MINUS STAR LB RB LT GT".split())
keywords = "if then else for to downto do while repeat until array of procedure function div mod const type and or not forward".split()
tokens += ["Y" + k.upper() for k in keywords] + ["YDOTDOT"]
grammar = []


def select(name, *indexes):
    body = source.split("\n" + name + ":", 1)[1].split("\n\t\t;", 1)[0]
    choices = re.split(r"\n\s*\|[ \t]*\n", body)
    rules = []
    for i in indexes:
        line = choices[i].strip().splitlines()[0]
        rhs = re.split(r"\t=|%prec|/\*", line)[0].strip()
        for char, key in zip(punct, tokens[8:]):
            rhs = rhs.replace("'" + char + "'", key)
        rules.append(rhs)
    grammar.append(name + ": " + " | ".join(rules))


select("goal", 0)
select("prog_hedr", 0)
select("block", 0)
select("decls", 0, 2)
select("decl", 3)
select("var_decl", 0, 1)
for name in [
    "type_id",
    "phead",
    "pheadres",
    "struct_type",
    "array_id",
    "qual_var",
    "func_id",
    "stat_lsth",
    "proc_id",
    "assign",
    "wexpr",
]:
    select(name, 0)
for name in [
    "simple_type_list",
    "expr_list",
    "stat_list",
    "id_list",
    "wexpr_list",
    "addop",
    "variable",
    "procs",
    "params",
    "param_list",
    "porf",
    "ftype",
]:
    select(name, 0, 1)
select("stat", 0, 2, 3, 5, 6, 9, 10, 11, 12, 14, 15)
select("proc", 1)
select("param", 0)
select("type", 0, 2)
select("simple_type", 0, 2)
select("const", 1)
select("number", 1)
select("relop", *range(6))
select("expr", 1, 2, 3, 4, 5, 7, 8, 11, 13, 14)
select("divop", 0, 2, 3)
# Extend the Berkeley subset with typed declarations and forward headings.
extra = {
    "decl": "constants | aliases",
    "proc": "phead YFORWARD SEMI",
    "param": "YVAR id_list COLON type_id",
    "const": "YID | YSTRING | MINUS YINT | PLUS YINT",
    "expr": "YNOT expr",
    "addop": "YOR",
    "divop": "YAND",
}
grammar = [
    line + " | " + extra[line.split(":")[0]] if line.split(":")[0] in extra else line
    for line in grammar
]
grammar += [
    "constants: YCONST YID EQ const SEMI | constants YID EQ const SEMI",
    "aliases: YTYPE YID EQ type SEMI | aliases YID EQ type SEMI",
]
print("\n".join(grammar))
parser = Lark(
    "\n".join(grammar) + "\n%declare " + " ".join(tokens[1:]),
    start="goal",
    parser="lalr",
)
table = parser.parser.parser._parse_table
symbols = ["$END"] + tokens[1:] + [s.split(":")[0] for s in grammar]
states = [table.start_states["goal"]]
rows, reductions, offsets = [], [], []
for state in states:
    offsets.append(len(rows))
    for symbol, (kind, arg) in sorted(table.states[state].items()):
        if kind == Shift:
            if arg not in states:
                states.append(arg)
            action = states.index(arg) + 1
        else:
            rule = (len(arg.expansion), symbols.index(arg.origin.name))
            if rule not in reductions:
                reductions.append(rule)
            action = reductions.index(rule) + 1
        rows.extend([symbols.index(symbol) + (128 if kind != Shift else 0), action])
    rows.append(255)
print(len(states), len(reductions))
assert len(states) < 256 and len(reductions) < 256 and len(symbols) < 127
with open("tokens.h", "w") as out:
    for i, name in enumerate(tokens):
        print("#define T_" + name, i, file=out)
    print("#define KEYWORDS " + ",".join('"' + k + '"' for k in keywords), file=out)
with open("tables.h", "w") as out:
    print("#define FINAL", states.index(table.end_states["goal"]), file=out)
    for name, data, typ in [
        ("offsets", offsets, "unsigned"),
        ("rows", rows, "unsigned char"),
        ("reduce_by", sum(map(list, reductions), []), "unsigned char"),
    ]:
        print("static const", typ, name + "[] = {", file=out)
        for i in range(0, len(data), 20):
            print(",".join(map(str, data[i : i + 20])) + ",", file=out)
        print("};", file=out)
