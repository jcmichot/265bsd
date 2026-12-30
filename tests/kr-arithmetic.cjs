/*
 * node tests/kr-arithmetic.cjs "$DEPS" [path/to/older/265bsd]
 *
 * Assemble the individual libc members in isolation and execute their
 * exact bytes on the Apple2js 65C02 core. No boot image is required.
 * Mean cycle counts include RTS and exclude the caller's JSR.
 */
'use strict';
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {execFileSync} = require('node:child_process');

const deps = path.resolve(process.argv[2]);
const ts = require(path.join(deps, 'ts/lib/typescript.js'));
require.extensions['.ts'] = (mod, file) => {
    const compilerOptions = {target: ts.ScriptTarget.ES2020, module: ts.ModuleKind.CommonJS};
    const source = fs.readFileSync(file, 'utf8');
    mod._compile(ts.transpileModule(source, {compilerOptions}).outputText, file);
};
const {CPU6502} = require(path.join(deps, 'cpu/js/cpu6502.ts'));

function assemble(work, root, op) {
    fs.writeFileSync(path.join(work, 'routine.s'), [
        '.setcpu "65C02"', 'FN_' + op + ' = 1', '.include "x80/libc65.inc"', ''
    ].join('\n'));
    execFileSync('cl65', ['-t', 'none', '--asm-include-dir', '.', '--asm-include-dir', root,
                          '-C', 'app.cfg', '-o', 'routine', 'routine.s'], {cwd: work});
    return fs.readFileSync(path.join(work, 'routine'));
}

// C leaves division by zero undefined. Check the historical libc result
// separately, including the sign adjustment for negative numerators.
function result(op, a, b) {
    const left = a << 16 >> 16;
    const right = b << 16 >> 16;
    switch (op) {
    case 'mul16': return a * b & 65535;
    case 'eq16': return +(a === b);
    case 'ne16': return +(a !== b);
    case 'udiv16': return b ? Math.trunc(a / b) : 65535;
    case 'umod16': return b ? a % b : a;
    case 'div16': return right ? Math.trunc(left / right) & 65535 : (left < 0 ? 1 : 65535);
    case 'mod16': return right ? (left % right) & 65535 : a;
    default: throw Error('Unknown helper ' + op);
    }
}

const edges = [
    0, 1, 2, 3, 7, 10, 31, 32, 63, 64, 127, 128, 129, 254, 255, 256, 257, 258, 511, 512, 513,
    1023, 2047, 4095, 16383, 16384, 16385, 32766, 32767, 32768, 32769, 32770, 49152,
    65279, 65280, 65281, 65533, 65534, 65535
];

function test(op, code) {
    const cpu = new CPU6502({flavor: 'rockwell65c02'});
    const ram = new Uint8Array(65536);
    cpu.addPageHandler({
        start: () => 0, end: () => 255,
        read: (page, offset) => ram[page * 256 + offset],
        write: (page, offset, value) => { ram[page * 256 + offset] = value; }
    });
    // These archive members have no relocation records. Deliberately run
    // them at an address different from the one used by the assembler.
    const pc = 0x5600;
    ram.set(code, pc);
    ram[0x1fe] = 0xff;
    ram[0x1ff] = 0x0f;
    const stopped = () => cpu.getPC() === 0x1000;
    let count = 0;
    function check(a, b) {
        ram[0x28] = b;
        ram[0x29] = b >> 8;
        cpu.setState({a: a & 255, x: a >> 8, y: 19, s: 0x20 | (a & 1), pc, sp: 0xfd, cycles: 0});
        cpu.stepN(600, stopped);
        const end = cpu.getState();
        const actual = end.a + (end.x << 8);
        const expected = result(op, a, b);
        if (actual !== expected || !stopped() || end.sp !== 0xff)
            throw Error([op, a, b, 'expected', expected, 'observed', actual, JSON.stringify(end)].join(' '));
        count++;
        return end.cycles;
    }

    let edge = 0, byte = 0, random = 0;
    for (const a of edges) for (const b of edges) edge += check(a, b);
    for (let a = 0; a < 256; a++) for (let b = 0; b < 256; b++) byte += check(a, b);

    let seed = 38417;
    function rand() {
        seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
        return seed >>> 16;
    }
    for (let i = 0; i < 65536; i++) {
        const a = rand(), b = rand();
        random += check(a, b);
        // Stress the 9th remainder bit and the signed small-divisor path.
        check(a, b & 255);
        check(a, 0xff00 | (b & 255));
    }
    return [count, code.length, Math.round(edge / edges.length ** 2),
            Math.round(byte / 65536), Math.round(random / 65536)];
}

const roots = {current: path.resolve(__dirname, '..')};
if (process.argv[3]) roots.reference = path.resolve(process.argv[3]);
const work = fs.mkdtempSync(path.join(os.tmpdir(), 'pcc-arithmetic-'));
try {
    // Character classification routines are never selected in this test.
    fs.mkdirSync(path.join(work, 'out'));
    fs.writeFileSync(path.join(work, 'out', 'ctype.inc'), '');
    fs.writeFileSync(path.join(work, 'app.cfg'), [
        'MEMORY { ROM: start = $3000, size = $4000, file = %O; }',
        'SEGMENTS { CODE: load = ROM, type = ro; }', ''
    ].join('\n'));
    console.log('source helper checks bytes cycles-edge cycles-byte cycles-random');
    for (const op of ['mul16', 'div16', 'udiv16', 'mod16', 'umod16', 'eq16', 'ne16']) {
        for (const [label, root] of Object.entries(roots)) {
            const code = assemble(work, root, op);
            console.log(label, op, ...test(op, code));
        }
    }
} finally {
    fs.rmSync(work, {recursive: true, force: true});
}
