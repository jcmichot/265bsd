"""Small deterministic regressions for the banked GNU shell engine."""
import subprocess
import sys

cases = [
    ('echo $BASH_VERSION', '2.05b.0(1)-release\n'),
    ('echo $((6*7))', '42\n'),
    ('echo $((32768+1))', '32769\n'),
    ('echo $((2**10))', '1024\n'),
    ('v=hello; echo "$v"', 'hello\n'),
    ('for x in a b; do echo $x; done', 'a\nb\n'),
    ('f() { echo "$1"; }; f ok', 'ok\n'),
    ('a=(one two); echo ${a[1]}', 'two\n'),
    ('case abc in a*) echo ok;; esac', 'ok\n'),
    ('echo {a,b}', 'a b\n'),
    ('[[ x == x ]] && echo yes', 'yes\n'),
    ('printf "%s %d\\n" abc 65', 'abc 65\n'),
    ('printf "%.2f" 2.125', '2.12'),
    ('exit 7', ''),
]
for command, expected in cases:
    print(command, flush=True)
    subprocess.run(['node', 'tests/gnu-flat.cjs', sys.argv[1], sys.argv[2],
                    '-c '+command, '7' if command == 'exit 7' else '0', expected],
                   check=True, timeout=60)
print(len(cases), 'GNU engine checks passed')
