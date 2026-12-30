#!/bin/sh
# Run from the repository root with Apple2js dependencies, the older
# release image, and a directory for logs. All guest writes are private.
set -eu
deps=${1:?Apple2js dependencies}
old=${2:?0.27.14 image}
logs=${3:?log directory}
# Optional fourth argument for profiling a baseline stored separately.
oldlabels=${4:-$(dirname "$old")/tests/symbols/kernel.lbl}
mkdir -p "$logs"
for n in 1 7 31; do
    for v in 02714 02716; do
        disk=265bsd-02716.po
        if [ "$v" = 02714 ]; then disk=$old; fi
        COMMANDS='win16 a,win16 b,win16 c' python3 tests/window.py "$deps" "$n" "$disk" >"$logs/$v-$n" 2>&1
        python3 tests/arena-bench.py "$deps" "$n" "$disk" >"$logs/c$v-$n" 2>&1
    done
    OLD="$old" COMMANDS='win20 a,win20 b,win20 c,winfull d,over,wrap,damage,legacy,as -o z.o z.s,ld -X -o large z.o,file large,large,lex long.l,yacc -d long.y,cat y.tab.h,win16 e,date,fsck' \
        python3 tests/window.py "$deps" "$n" 265bsd-02716.po >"$logs/wide$n" 2>&1
    python3 tests/languages.py "$deps" "$n" >"$logs/languages$n" 2>&1
    python3 tests/xpipe.py "$deps" "$n" "$old" --baseline >"$logs/oldpipe$n" 2>&1
    python3 tests/xpipe.py "$deps" "$n" "$disk" --stress >"$logs/x$n" 2>&1
    python3 tests/genpipe.py "$deps" "$n" "$disk" >"$logs/gen$n" 2>&1
    python3 tests/xpipe-disk.py "$deps" "$n" "$disk" >"$logs/fd$n" 2>&1
    python3 tests/switchbench.py "$deps" "$n" "$disk" >"$logs/bench16-$n.json"
    if [ -f "$oldlabels" ]; then
        python3 tests/switchbench.py "$deps" "$n" "$old" "$oldlabels" >"$logs/bench14-$n.json"
    else
        echo "Old kernel.lbl unavailable, skipping old gate trace" >&2
    fi
    echo "PASS: $n auxiliary banks"
done
