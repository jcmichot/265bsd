set -eu
image=v$1/V7-02739-WIP$1.po
stem=v12/log/$2-$3-$4
case $4 in lan*) export CRYSTAL=1 LANCE=1 TRACE=1;; esac
case $4 in
    lan|cs|oddcs|longcs) export CRYSTAL=1 ALLOW_PUT=1 TRACE=1;plan=v12/cs.json
        if [ "$4" = oddcs ]; then export ODD=1; fi
        if [ "$4" = longcs ]; then plan=v12/longcs.json; fi;;
    double) export LOCAL_COPY=1;plan=v12/double.json;;
    lanlocal|loccs|locw)
        if [ "$4" = loccs ]; then export CRYSTAL=1; fi
        export LOCAL_COPY=1
        python3 v12/plan.py "$image" | python3 -c 'import json,sys; print(json.dumps([t for t in json.load(sys.stdin) if t["cmd"].startswith(("cp ","dd ","fsck"))]))' > "$stem.json"
        plan=$stem.json;;
    lanwindow|cswindow) export CRYSTAL=1 TRACE=1;plan=v12/window.json;;
    legacy) export CRYSTAL=1 TRACE=1;plan=v12/legacy.json;;
    std) python3 v12/plan.py "$image" > "$stem.json"; plan=$stem.json;;
    put) export ALLOW_PUT=1;plan=v12/put.json;;
    *) plan="v12/$4.json";;
esac
python3 v12/run.py "$image" --banks "$3" --deps "$DEPS" --plan "$plan" --csv "$stem.csv" >"$stem.log" 2>&1
