"""Run Pascal integration checks on a private copy of the release image.

From the source root:
    python3 ports/pascal/test.py DEPS AUX_BANKS IMAGE [case ...]
Examples: hello xmix numfile pix pxp pixwide xbench
Use --bench alone after IMAGE to compare the four fixed workloads.
"""

from pathlib import Path
import os, sys, struct, tempfile, subprocess, json

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
from installbin import Volume

results = {
    "hello": ["Hello from Berkeley Pascal", "Result = 42"],
    "features": ["43", "49", "43"],
    "edges": ["1", "11", "12"],
    "matrix": ["2513"],
    "large": ["163"],
    "many": ["1071"],
    "big": ["1947"],
    "stress": ["119", "334", "150"],
    "full": ["32767"],
}
results.update(
    varpage=["31", "52"],
    typed=["KTRUE-2", "FALSE"],
    nested=["17"],
    mutual=["TRUE", "FALSE"],
    recur=["120"],
)
results.update(control=["3", "42"], records=["15"], vector=["42"], pointer=["42", "77"])
results.update(files=["N=  123 A"])
results.update(
    sets=["42", "7", "9"],
    realnum=["3.25", "3.00", "3"],
    math=["0.84", "0.54", "0.79", "1.00"],
)
results.update(ranges=["9"])
results.update(
    combine=["2"],
    checkrange=["Pascal: subrange high"],
    checkptr=["Pascal: invalid pointer"],
)
results.update(keyboard=["42"])
results["shadow"] = ["TRUE", "FALSE"]
results.update(set256=["256", "1"], heapbig=["550", "0"])
results["binary"] = ["-1234", "30000", "42"]
results.update(
    longs=["210009", "210", "9", "2147483647"],
    floats=["1.00", "3.00"],
    readreal=["25.50"],
)
results.update(structs=["42"], cube=["8"])
results["copyrec"] = ["42"]
results.update(badcube=["Pascal: array index"], reuse=["42", "123"])
results.update(product=["120000"], setio=["Q"])
results.update(
    numarr=["210009"],
    numrec=["70000", "2.50"],
    numproc=["280020"],
    numfile=["-70000", "2147483647", "42"],
)
results.update(numio=["-70000", "42"], numreal=["2.50"], numloop=["350000"])
results.update(
    numall=["70000", "70001", "42"],
    numdbl=["1", "2"],
    numint=["120000"],
    numgrid=["70001.75"],
    numedge=["Pascal: array index"],
)
results.update(
    numrw=["1", "2", "3"], numforce=["120000"], numshort=["Pascal: truncated component"]
)
results["numplain"] = ["120000"]
results["numrange"] = ["1.25"]
results["numspan"] = ["200"]
results["sparse"] = ["70123","77111","45678","45678","123456"]
results.update(
    xset=["70000", "1"], xptr=["70001", "1"], xvar=["70000", "42"], xnest=["70012"]
)
results.update(xmix=["70009"], xbench=["117"])
results.update(
    xscope=["1.75"], xflags=["70000", "42", "1"], xfreed=["Pascal: invalid pointer"]
)
results["xwith"] = ["70000"]
results.update(twofor=["5050"], forbounds=["6"], bounds=["Pascal: array index"])
results.update(widefor=["5050"], smallarr=["44"])
results.update(loop=["31375"])
deps, banks, disk = sys.argv[1:4]
kib = (int(banks) + 1) * 64
cases = sys.argv[4:] or ["hello", "xmix"]
benchmark = cases == ["--bench"]
if benchmark:
    cases = ["hello", "loop", "matrix", "xmix"]
drivers = [name for name in cases if name in ("pix", "pxp", "pixwide")]
cases = [name for name in cases if name not in drivers]
image = Path(disk).read_bytes()


def inode(volume, path):
    n = 2
    for part in path.strip("/").split("/"):
        n = volume.entries(n)[part]
    return n


if benchmark:
    # The reference volume predates loop.p. Use identical input on both disks.
    private = Volume(bytearray(image))
    directory = inode(private, "/usr/local/pascal")
    private.file(directory, "loop.p", (Path(__file__).parent / "examples/loop.p").read_bytes(), 0o100644)
    image = private.data

script = (root / "tests/test-apple2js.cjs").read_text()
marker = "else await until('','Cards: last scan');"
assert script.count(marker) == 1
commands = r"""
    const pasWrite=main.write.bind(main);
    main.write=(p,o,v)=>{
        if(p===0x68 && o===0xfb && v) assert.fail('BRK32 lease '+v);
        pasWrite(p,o,v);
    };
    await until('mem',nb+' AUX BANKS / '+(64+64*nb)+' KIB');
    await until('uname -v','2.65BSD');
    await until('man pc','Pascal');
    await until('cd /usr/local/pascal','');

    for(const [name,expectedLines] of Object.entries(PASCAL_CASES)){
        // Keep results on persistent V7 blocks. /tmp may have RAM-only data.
        const dest='/p'+name;
        const legacy=['bounds','smallarr','full','big','stress','vector','varpage','large','cube','badcube','ranges'];
        const mode=legacy.includes(name)?'-s ':name==='numforce'?'-w ':'';
        const startCompile=cpu.getCycles();
        await until('pc '+mode+'-o '+dest+' '+name+'.p','PC DRIVER OK');
        const compileCycles=cpu.getCycles()-startCompile;
        assert.equal(screen().split('\n').at(-2).trim(),'PC DRIVER OK',screen());
        await until('file '+dest,'65C02 executable');
        for(let rep=0;rep<RUN_COUNT;rep++){
            const startRun=cpu.getCycles();
            await until(name==='readreal' ? dest+'\r12.75' : name==='keyboard' ? dest+'\r15 27' : dest,expectedLines.at(-1));
            const runCycles=cpu.getCycles()-startRun;
            const values=screen().split('\n').map(s=>s.trim()).slice(-1-expectedLines.length,-1);
            assert.deepEqual(values,expectedLines,screen());
            console.log('BENCH',name,64+64*nb,compileCycles,runCycles);
            console.log('PASS',name,values.join(' '));
        }
    }
    for(const mode of PASCAL_DRIVERS){
        const wide=mode==='pixwide';
        const cmd=wide?'pix -w numforce.p':mode+' profile.p';
        await until(cmd,mode==='pxp'?'PXP OK':'PIX OK');
        const result=screen().split('\n').map(s=>s.trim());
        assert.ok(result.includes(wide?'120000':'15'),screen());
        if(mode==='pxp')assert.ok(result.includes('L6 5'),screen());
        console.log('PASS',mode);
    }
    await until('fsck','FSCK OK');
    fs.writeFileSync('result.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
""".replace("PASCAL_CASES", json.dumps({k: results[k] for k in cases})).replace("PASCAL_DRIVERS", json.dumps(drivers))
commands = commands.replace("RUN_COUNT", "3" if benchmark else "1")
with tempfile.TemporaryDirectory() as tmp:
    w = Path(tmp)
    (w / "test.po").write_bytes(image)
    (w / "boot.cjs").write_text(script.replace(marker, marker + commands))
    (w / "deps").symlink_to(Path(deps).resolve())
    subprocess.run(
        ["node", "boot.cjs", "--console"],
        cwd=w,
        check=True,
        env=dict(
            os.environ,
            BANKS=str(kib // 64 - 1),
            MB_SLOT="0" if benchmark else "1",
            TIMER="0" if benchmark else "2",
            INIT_TEST="1",
            IMAGE=str(w / "test.po"),
        ),
    )
    v = Volume(bytearray((w / "result.po").read_bytes()))
    assert not {"pcjob", "pxrun", ".parray", ".pas.sym"}.intersection(
        v.entries(inode(v, "/tmp"))
    )
    for name in cases:
        files = {
            "numfile": ("nums.bin", struct.pack("<ii", -70000, 2147483647)),
            "numio": ("vals.bin", struct.pack("<ifd", -70000, 1.5, 16777217.25)),
            "numall": ("all.bin", struct.pack("<id", 70001, 16777217.25)),
            "numdbl": ("real.bin", struct.pack("<dd", -123456.75, 16777217.125)),
            "numrw": ("real32.bin", struct.pack("<ff", 1.25, -2.5)),
            "numplain": ("plain.bin", struct.pack("<i", 120000)),
            "binary": ("nums.bin", struct.pack("<ii", -1234, 30000)),
        }
        if name in files:
            filename, expected = files[name]
            raw = v.bytes(inode(v, "/usr/local/pascal/" + filename))
            assert raw == expected, (raw.hex(), expected.hex())
            print("PASS typed bytes", raw.hex())
        n = inode(v, "/p" + name)
        exe = v.bytes(n)
        header = struct.unpack_from("<8H", exe)
        assert header[0] == 0o407 and header[5] == 0x8000 and header[7] == 4, (
            name,
            n,
            header,
            len(exe),
        )
        assert v.word(v.node(n)) & 0o1000
        print(name, len(exe), "bytes x80")
    print(f"PASS {kib} KiB, BRK32 inactive, temporary files removed")
