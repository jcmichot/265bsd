#!/usr/bin/env node
// Test du chargeur 2.65BSD 0.27.40 avec les dépendances de docs/EMULATORS.md.
// node boot-check.cjs 265bsd deps disque.po logo.DHR [1|31|64]
// Remplacer le dernier fichier par logo.HGR ou par - pour le témoin sans écran.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');

// Apple2js gère la MMU. Ce petit observateur remplace uniquement le rendu
// absent du banc sans écran. Il lit les deux banques physiques, indépendamment
// du mappage mémoire du processeur au moment du basculement.
function monitor(cpu, main, aux, reference) {
    const expected = reference === '-' ? null : fs.readFileSync(reference);
    const double = expected?.length === 16384;
    if (expected) assert.ok(double || expected.length === 8192, 'Taille vidéo invalide');
    let text = true, mixed = false, hires = false, col80 = false;
    let dhgr = false, alt = false, page = 1, start = null, stop = null;
    let armed = false;
    function compare() {
        assert.ok(expected, 'Passage en mode graphique inattendu');
        assert.equal(page, 1, 'Page vidéo');
        assert.ok(hires && !mixed, 'HGR plein écran attendu');
        assert.equal(dhgr && col80, double, 'Mode DHGR');
        let offset = 0;
        for (const [name, ram] of double ? [['AUX', aux], ['MAIN', main]] : [['MAIN', main]]) {
            for (let a = 0x2000; a < 0x4000; ++a) {
                const actual = ram.read(a >> 8, a & 255);
                if (actual !== expected[offset]) {
                    throw Error(name + ' $' + a.toString(16) + ' lu ' + actual + ', attendu ' + expected[offset]);
                }
                ++offset;
            }
        }
    }
    return {
        reset() { text = true; mixed = hires = col80 = dhgr = alt = false; page = 1; },
        arm() { armed = true; },
        page(n) { page = n; },
        _80col(b) { col80 = b; }, is80Col() { return col80; },
        altChar(b) { alt = b; }, isAltChar() { return alt; },
        doubleHires(b) { dhgr = b; }, isDoubleHires() { return dhgr && col80; },
        isText() { return text; }, isHires() { return hires; }, isMixed() { return mixed; },
        io(o) {
            switch (o) {
            case 0x50:
                if (armed && text) {
                    assert.equal(start, null, 'Affichage répété');
                    compare();
                    start = cpu.getCycles();
                }
                text = false;
                break;
            case 0x51:
                if (armed && !text && start !== null) {
                    compare();
                    stop = cpu.getCycles();
                }
                text = true;
                break;
            case 0x52: mixed = false; break;
            case 0x53: mixed = true; break;
            case 0x54: page = 1; break;
            case 0x55: page = 2; break;
            case 0x56: hires = false; break;
            case 0x57: hires = true; break;
            }
        },
        check() {
            assert.ok(armed, 'Entrée $0801 jamais exécutée');
            assert.ok(text && (col80 || process.env.LAUNCHER) && page === 1, 'Console texte 80 colonnes attendue');
            if (expected) {
                assert.ok(start !== null && stop > start, 'Logo absent ou non refermé');
                console.log(double ? 'DHGR' : 'HGR', expected.length, 'octets conformes à l’ouverture et à la fermeture,',
                            stop - start, 'cycles affichés');
            }
            if (!process.env.LAUNCHER) console.log('Console 80 colonnes OK');
        }
    };
}
module.exports = monitor;

if (require.main === module) {
    const [tree, deps, image, ref, banks] = process.argv.slice(2);
    if (!ref || (banks && !['1', '31', '64'].includes(banks))) {
        throw Error('node boot-check.cjs 265bsd deps disque.po logo.DHR|logo.HGR|- [1|31|64]');
    }
    // Les changements ne concernent que la chaîne passée au processus Node.
    // Le banc SmartPort utilise une copie en mémoire de l’image disque.
    let source = fs.readFileSync(path.join(tree, 'tests/test-apple2js.cjs'), 'utf8');
    function inject(anchor, replacement) {
        assert.equal(source.split(anchor).length, 2, 'Banc incompatible, chercher ' + anchor);
        source = source.replace(anchor, () => replacement);
    }
    // Use sector views on a private host buffer to limit peak memory.
    source = source.replace("Uint8Array.from(fs.readFileSync(process.env.IMAGE||'out/bsd65.po'))",
                            'fs.readFileSync(process.env.IMAGE)');
    source = source.replace("const source = fs.readFileSync(path, 'utf8');",
        `const source = fs.readFileSync(path, 'utf8').replace(
            'new Uint8Array(rawData.slice(offset, offset + 0x200))',
            'new Uint8Array(rawData, offset, 512)');`);
    if (!process.env.LAUNCHER)
        inject('const initial=Buffer.from(bytes);','const initial=bytes;');
    const depPath = JSON.stringify(path.resolve(deps) + '/').slice(1, -1).replaceAll("'", "\\'");
    source = source.replaceAll('./deps/', () => depPath);
    inject('const vm=new Proxy({},{get:()=>()=>false});',
           'const vm=require(process.env.OBSERVER)(cpu,main,banks[0],process.env.VIDEO);');
    inject('ioSwitch(o,v) {', 'ioSwitch(o,v) { if (o >= 0x50 && o <= 0x57) vm.io(o);');
    // Le banc sans interface n’a pas d’horloge de balayage. Modéliser RDVBLBAR
    // du //e NTSC pour les chargeurs synchronisés sur le retour vertical.
    inject('cpu.addPageHandler(mmu);', `
        const access = mmu._access.bind(mmu);
        mmu._access = (off, value) => off === 0x19 && value === undefined
            ? (cpu.getCycles() % (65*262) < 65*192 ? 0x80 : 0) : access(off, value);
        cpu.addPageHandler(mmu);`);
    // Optional transport model for the MAME launcher. Trap only its
    // doorbell and compare the entire relocated kernel before entry.
    if (process.env.LAUNCHER) {
        inject('const initial=Buffer.from(bytes);', `
            const initial=bytes; const sector0=Buffer.from(bytes.subarray(0,512));
            bytes.set(fs.readFileSync(process.env.LAUNCHER).subarray(0,512));`);
        inject('if(pc===0x1000) active=true;', `
            if(pc===0x801)vm.arm();
            if(pc===0x891 && main.read(2,255)===0xb6) {
                const word=a=>cpu.read(a)+256*cpu.read(a+1);
                const cmd=cpu.read(0x42);
                if(cmd===1){
                    const start=word(0x46)*512, addr=word(0x44);
                    for(let j=0;j<512;j++)main.write((addr+j)>>8,(addr+j)&255,start===0?sector0[j]:initial[start+j]);
                }else assert.equal(cmd,0);
                main.write(2,254,0);
            }
            if(pc===0x1000){
                vm.check();
                for(let j=0;j<45*512;j++)assert.equal(cpu.read(0x1000+j),initial[1026*512+j]);
                console.log('PASS simulated bridge, all 45 kernel blocks restored');
                process.exit(0);
            }`);
    } else
    inject('if(pc===0x1000) active=true;', 'if(pc===0x801) vm.arm(); if(pc===0x1000) active=true;');
    inject("else await until('','Cards: last scan');", `else await until('','Cards: last scan');
        assert.equal(seen.size,3);
        vm.check();
        await until('uname -v','2.65BSD 0.27.40 APPLE2E');
        await until('sysctl kern.osrelease','kern.osrelease: 0.27.40');
        await until('fsck','FSCK OK');
        assert.ok(vm.isText() && vm.is80Col(), "Console après fsck");
        return null;`);
    for (const count of banks ? [banks] : ['1', '64']) {
        console.log('Apple //e Enhanced, SmartPort, banques auxiliaires', count);
        const run = spawnSync(process.execPath, ['-', '--console'], {
            input: source, stdio: ['pipe', 'inherit', 'inherit'],
            env: { NODE_OPTIONS:'--max-old-space-size=100', LAUNCHER:process.env.LAUNCHER, IMAGE: path.resolve(image), OBSERVER: __filename, BANKS: count,
                   VIDEO: ref === '-' ? '-' : path.resolve(ref), TIMER: '2', MB_SLOT: '1' }
        });
        if (run.error) throw run.error;
        assert.equal(run.status, 0, 'Échec du test');
    }
}
