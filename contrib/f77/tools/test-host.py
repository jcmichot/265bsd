#!/usr/bin/env python3
"""Exercise the WIP14 pipeline and fail-closed specification rules.
Host execution is an oracle, not a substitute for native 128 KiB tests.
"""
from pathlib import Path
import tempfile
import subprocess
import os
import argparse

if not __debug__:
    raise SystemExit("Disable Python -O to run assertion-based tests")

root = Path(__file__).resolve().parents[1]
cc = os.environ.get("CC", "cc")
ap = argparse.ArgumentParser()
ap.add_argument("--mock-x80", type=Path, help="BSD reference root; exercise X80 branches on host files")
ap.add_argument("--arena", action="store_true", help="exercise 320 common scalars in two units")
options = ap.parse_args()
if options.mock_x80: options.mock_x80=options.mock_x80.resolve()
# Conservative host budgets keep the WIP14 stress on faralloc even if a
# pass now has more headroom in the extended X80 window. Buffer sizes
# below follow the 0.27.18 cc65 build.
budgets = {"parse": 6500, "sem": 768, "decl": 640, "share": 512,
           "type": 512, "bound": 512, "static": 512, "gen": 900,
           "rel": 512, "carg": 512, "index": 512, "complex": 512}
far_passes = {"share", "bound", "decl", "sem", "static", "rel", "carg",
              "type", "complex", "index"}
with tempfile.TemporaryDirectory() as work:
    w = Path(work)
    def run(*cmd):
        env = dict(os.environ, F77_MOCK_ROOT=str(w),
                   F77_MOCK_FREE=str(budgets.get(Path(cmd[0]).name,8192)))
        return subprocess.run([str(x) for x in cmd], capture_output=True, text=True, env=env,cwd=w)
    for name in ("lex", "io", "rel", "carg", "type", "index", "complex", "ctl", "share", "bound", "decl", "math", "parse", "sem", "gen", "static"):
        extra = [root/"src/cards.c"] if name == "lex" else []
        flags = []
        if options.mock_x80:
            flags = ["-DF77_X80", "-DF77_MOCK_X80", "-I", root/"tools/host-x80",
                     "-I", options.mock_x80/"x80"]
            if name in far_passes:
                flags += ["-DF77_FAR"]
            if name == "rel":
                flags += ["-DPASS_BUFFER=128"]
            elif name in far_passes or name == "gen":
                flags += ["-DPASS_BUFFER=512", "-DF77_REUSE_BLOCK"]
            extra += [root/"tools/host-x80/x80mock.c"]
        p = run(cc, "-O2", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-Wno-unused-variable", *flags,
                root/f"src/{name}pass.c", *extra, "-o", w/name)
        assert not p.returncode, p.stderr
    # Compile the exact token probe in host mode, then compare every
    # positive bypass decision against the original normalizer's bytes.
    p = run(cc, "-O2", "-Wall", "-Wextra", "-Wno-unused-function",
            root/"src/skippass.c", "-o", w/"skip")
    assert not p.returncode,p.stderr
    aliases={"io":"f77io","rel":"f77rel","carg":"f77cargs",
             "type":"f77type","index":"f77index","complex":"f77complex",
             "ctl":"f77ctl","share":"f77share","bound":"f77bound","math":"f77math"}
    # Compare every subrange of the ten optional passes with the frozen
    # WIP14 test oracle, including the transformed input of each stage.
    p = run(cc, "-O2", "-Wall", "-Wextra", "-I", root / "src",
            root / "tools/host-x80/skip_native.c", "-o", w / "oracle")
    assert not p.returncode, p.stderr
    checked_streams = {}
    ranges = 0

    def check_ranges(path):
        global ranges
        data = path.read_bytes()
        if data in checked_streams:
            return checked_streams[data]
        baseline = run(w / "oracle", path)
        assert not baseline.returncode, baseline.stderr
        decisions = baseline.stdout.strip()
        assert len(decisions) == len(aliases) and set(decisions) <= {"S", "R"}
        for first in range(len(aliases)):
            for last in range(first, len(aliases)):
                # The sentinel for a completely skipped range is last + 1.
                expected = decisions.find("R", first, last + 1)
                if expected < 0:
                    expected = last + 1
                got = run(w / "skip", "-range", first, last, path)
                assert not got.returncode, (path, first, last, got.stderr)
                assert got.stdout.strip() == str(expected), (
                    path, first, last, decisions, expected, got.stdout
                )
                ranges += 1
        checked_streams[data] = decisions
        return decisions

    skips = runs = direct = 0
    # A crash, or a failure before reaching the intended language rule,
    # must not turn a negative fixture into a passing test.
    rejected_by = {
        "char_array": "rel", "char_numeric": "type",
        "complex_array": "complex", "complex_real_store": "complex",
        "write_parameter": "decl", "logical_add": "gen",
        "logical_store": "gen", "data_array": "decl",
        "duplicate_type": "decl", "rank8": "bound",
        "variable_power": "gen", "bad_common_array": "sem",
        "save_all": "share", "reversed_bounds": "bound",
        "nonliteral_bounds": "bound", "equiv_type": "static",
        "equiv_array": "share", "common_type": "static",
        "common_length": "share",
    }

    def chain(src, base, reject=False):
        global skips, runs, direct
        # Always run the original normalizers. For every bypass, the
        # normalized output must match the preceding stream byte for byte.
        def artifact(ext):
            return w / (base + "." + ext)

        commands = [(w / "lex", src, artifact("u"))]
        previous = "u"
        for stage, ext in (
            ("io", "i"), ("rel", "l"), ("carg", "a"), ("type", "z"),
            ("index", "j"), ("complex", "k"), ("ctl", "v"), ("share", "x"),
            ("bound", "y"), ("decl", "t"),
        ):
            commands.append((w / stage, artifact(previous), artifact(ext)))
            previous = ext
        c = artifact("c")
        commands.extend([
            (w / "math", artifact("t"), root / "artifacts/f77math.tbl", artifact("m")),
            (w / "parse", artifact("m"), root / "artifacts/f77.tbl", artifact("r")),
            (w / "sem", artifact("m"), artifact("r"), artifact("s")),
            (w / "gen", artifact("s"), artifact("h")),
            (w / "static", artifact("s"), artifact("h"), c),
        ])
        for cmd in commands:
            name=Path(cmd[0]).name
            bypass=False
            if name in aliases:
                decision=run(w/"skip",aliases[name],*cmd[1:])
                assert not decision.returncode,decision.stderr
                assert decision.stdout.strip() in {"SKIP", "RUN"}, decision.stdout
                bypass=decision.stdout.strip()=="SKIP"
                expected = check_ranges(cmd[1])[list(aliases).index(name)]
                assert bypass == (expected == "S"), (base, name, expected)
                if bypass:skips+=1
                else:runs+=1
            p = run(*cmd)
            if bypass:
                assert not p.returncode,(base,name,"unsafe bypass",p.stdout,p.stderr)
                assert cmd[1].read_bytes()==cmd[-1].read_bytes(),(base,name,"different bytes")
            if p.returncode:
                assert (reject and p.returncode > 0 and rejected_by[base] == name), (
                    base, cmd, p.returncode, p.stdout, p.stderr
                )
                assert not cmd[-1].exists(), cmd[-1]
                print("HOST REJECT",base,Path(cmd[0]).name)
                assert not list(w.glob("f7*")), list(w.glob("f7*"))
                return
        assert not reject, (base,"unexpected acceptance")
        # A plain stream goes straight from declarations to the parser
        # and from code generation to cc. Check both skipped outputs.
        if "R" not in check_ranges(artifact("u")):
            assert artifact("t").read_bytes() == artifact("m").read_bytes(), base
            assert artifact("h").read_bytes() == c.read_bytes(), base
            direct += 1
        assert not list(w.glob("f7*")), list(w.glob("f7*"))
        hostfio=w/"hostfio.c"
        hostfio.write_text((root/"runtime/fio.c").read_text().replace(
            "fd=open(fpaths+u*48,m-1);","fd=open(fpaths+u*48,m==1?0:577,0600);"))
        p = run(cc,"-std=gnu89","-include","stdio.h",c,root/"runtime/libF77.c",
                root/"runtime/libI77.c",hostfio,root/"runtime/fioout.c","-o",w/base)
        assert not p.returncode, p.stderr
        p = run(w/base)
        assert not p.returncode,p.stderr
        return p.stdout
    # Fixed-form inputs and exact expected output, including significant spaces.
    cases = {
        "mathname77": '7.000\n4.000\n',
        "chargs77": 'AXC\n',
        "chrel77": '1\n2\n',
        "sqrt77": '3.000\n',
        "dsqrt77": '4.000\n',
        "exp77": '2.718\n',
        "trig77": '0.000\n1.000\n',
        "log77": '0.000\n',
        "zargs77": '2.000\n-3.000\n',
        "ioback77": '23\n-9\n-9\n',
        "iotext77": 'N=  17!\n',
        "chidx77": '2\n',
        "breal77": '-1.250\n2.500\n',
        "dfloat77": '1.250\n-2.500\n',
        "iofmt77": '   12    -3\n12 -3\n',
        "iofile77": '12\n-7\n',
        "chsub77": '1BC 5\nAB\n3\n',
        "zarray77": '3.000\n-4.000\n',
        "zdiv77": '3.000\n4.000\n',
        "chpad77": 'Q   AB\n',
        "bmulti77": '13\n-8\n',
        "copyz77": '0.000\n0.000\n',
        "csmall77": '6.000\n4.000\n5.000\n14.000\n',
        "char77": "Ab'c \nXYZ  \nEnd = ok\n",
        "complex77": '6.000\n4.000\n5.000\n14.000\n',
        "block77": '7\n-3\n',
        "equiv77": '6\n9\n',
        "equivcm77": '8\n',
        "bounds77": '7\n13\n',
        "stdata77": '11\n-1\n12\n0\n',
        "common77": '8\n20\n',
        "save77": '11\n12\n',
        "blank77": '6\n',
        "arithif77": '-1\n0\n1\n',
        "compgoto77": '20\n99\n',
        "assgoto77": '10\n20\n',
        "logif77": '7\n9\n',
        "spec77": '9\n10\n',
        "implicit77": '8\n2.500\n',
        "logical77": 'T\nF\n2\n',
        "power77": '27\n-4\n',
        "elseif77": '2\n',
        "powedge77": '1\n4\n',
        "mixed77": 'T\n2.250\n8.000\n-3\n',
        "args": '-8\n70001\n',
        "matrix": '17\n',
        "func": '12\n',
        "float": '3.000\n1.000\n',
        "six": '21\n7\n',
        "realfunc": '3.000\n',
        "dblfunc": '1.000\n',
        "cube": '19\n23\n',
        "intr": '17\n-2\n',
        "features": '13\n',
        "first": '210009\n-34993\n',
        "edges": '-1\n',
        "zero": '7\n',
    }
    for base,expected in cases.items():
        result = chain(root / "tests" / (base + ".f"), base)
        assert result == expected, (base, result, expected)
        print("HOST PASS",base)
    bad = {
        "char_array":"      CHARACTER*3 A(2,2)\n",
        "char_numeric":"      CHARACTER A\n      A=1\n",
        "complex_array":"      COMPLEX Z(2,2)\n",
        "complex_real_store":"      COMPLEX Z\n      Z=3.0\n",

        "write_parameter":"      PARAMETER (I=2)\n      I=3\n",
        "logical_add":"      LOGICAL L\n      L=.TRUE.\n      I=L+1\n",
        "logical_store":"      LOGICAL L\n      L=1\n",
        "data_array":"      INTEGER I(2)\n      DATA I /1/\n",
        "duplicate_type":"      INTEGER I\n      REAL I\n",
        "rank8":"      INTEGER A(1,1,1,1,1,1,1,1)\n",
        "variable_power":"      I=2\n      J=3\n      K=I**J\n",
        "bad_common_array":"      COMMON /X/ I\n      INTEGER I(2)\n",
        "save_all":"      SAVE\n",
        "reversed_bounds":"      INTEGER A(5:2)\n",
        "nonliteral_bounds":"      INTEGER A(I:3)\n",
        "equiv_type":"      INTEGER I\n      REAL R\n      EQUIVALENCE (I,R)\n",
        "equiv_array":"      INTEGER I(2),J\n      EQUIVALENCE (I(1),J)\n",
        "common_type":"      INTEGER I\n      COMMON /X/ I\n",
        "common_length":"      INTEGER I,J\n      COMMON /X/ I,J\n",
    }
    assert bad.keys() == rejected_by.keys()
    for base,body in bad.items():
        src=w/(base+".f")
        src.write_text("      PROGRAM BAD\n"+body+"      END\n"+("      SUBROUTINE S\n      REAL R\n      COMMON /X/ R\n      END\n" if base in ("common_type","common_length") else ""))
        chain(src,base,True)
    base="negative_parameter"
    src=w/(base+".f")
    src.write_text("      PROGRAM P\n      PARAMETER (I=-2)\n      J=I**2\n      PRINT *,J\n      END\n")
    assert chain(src,base)=="4\n"
    print("HOST PASS",base)

    assert (skips, runs) == (627, 109), (skips, runs)

    if options.arena:
        base="common320"
        src=w/(base+".f")
        lines=["      PROGRAM MANY"]
        for prefix in ("V","W"):
            if prefix=="W":
                lines.append("      SUBROUTINE INC")
            names=[prefix+("%04d"%i) for i in range(320)]
            for i in range(0,320,8):
                group=",".join(names[i:i+8])
                lines.append("      INTEGER*2 "+group)
                lines.append("      COMMON /B%03d/ "%(i//8)+group)
            if prefix=="V":
                lines += ["      V0319=41","      CALL INC","      PRINT *,V0319"]
            else:
                lines += ["      W0319=W0319+1"]
            lines.append("      END")
        src.write_text("\n".join(lines)+"\n")
        assert chain(src,base)=="42\n"
        print("HOST PASS",base,"320 shared scalars, two units")

print("DIFFERENTIAL",skips,"identical bypasses,",runs,"full passes")
print("PLANNER", ranges, "ranges,", len(checked_streams), "distinct streams")
print("DIRECT", direct, "programs with identical math and storage outputs")
