    // Exercise the real on-disk manual viewer and its pager.
    await until('mem', (64+64*nb)+' KIB');
    const pages = [
        ['rsync', 0, 'rsync --list-only 192.0.2.1::pub/'],
        ['mount', 3, 'mount -t smbxfs -o ro,guest //192.0.2.10/public /smb'],
        ['nfs', 0, 'mount -t nfs -o ro 192.0.2.11:892/export /nfs'],
        ['smb', 1, 'smb get 192.0.2.10 public note /copie1']
    ];
    for (const [topic, more, example] of pages) {
        snapshots=[];
        keys.push(...Buffer.from('man '+topic+'\r'+' '.repeat(more)));
        await until('', '');
        const display = snapshots.concat(screen()).join('\n');
        assert.ok(display.includes(topic.toUpperCase()+'(1)    2.65BSD 0.27.40'),display);
        assert.ok(display.includes(example),display);
        console.log('PASS man', topic, example);
    }
    // Read the first page before the editor consumes the quit command.
    for(const [exe,quit,exit] of [
        ['vi', ':q\r', 'VI EXIT'],
        ['nano', '\x18', 'NANO EXIT'],
        ['ee', '\x18q', 'UE EXIT']
    ]) {
        const cmd = exe+' /usr/local/265BSD/TECH.TXT\r';
        snapshots=[];
        pending=cmd.length;
        keys.push(...Buffer.from(cmd+quit));
        await until('',exit);
        assert.equal(snapshots.length,1);
        assert.ok(snapshots[0].includes('TECHNICAL NOTES - APPLE //E ENHANCED'),snapshots[0]);
        assert.ok(snapshots[0].includes('CONTENTS'),snapshots[0]);
        console.log('PASS',exe,'TECH.TXT displayed, quit with',exit);
    }
    await until('sync','');
    fs.writeFileSync('after.po',Buffer.from((await sp.getBinary(1)).data));
    return null;
