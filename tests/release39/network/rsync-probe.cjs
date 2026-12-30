    else {
        const server='127.0.0.1:'+rsyncPort+':pub/';
        async function command65(cmd,expected,n){
            const before=requests;
            await until(cmd,expected);
            const output=screen().split('# '+cmd+'\n').at(-1);
            assert.ok(output.includes(expected),output);
            assert.equal(requests-before,n);
            console.log('PASS',expected,'payload requests',n);
        }
        async function snapshot(step){
            await until('sync','');
            fs.writeFileSync(step+'.po',Buffer.from((await sp.getBinary(1)).data));
        }
        await until('','Welcome to 2.65BSD');
        await until('uname -v',process.env.RELEASE);
        await until('mem',nb+' AUX BANKS / '+(64+nb*64)+' KIB');
        await until('ifconfig 10.0.0.8 255.255.255.0 10.0.0.1','W5100 SLOT 2');

        await command65('rsync --list-only '+server,'sub/empty',0);
        assert.ok(screen().includes('Protocol 29'));
        await command65('rsync -v --verify-disk --whole-file '+server+'test.txt /single',
                        '16641 bytes V7 MD4 OK',1);
        assert.ok(screen().includes('Checking V7'));
        const tree='rsync -v -rtp '+server+' /mirror';
        await command65(tree,'3 transferred, 0 skipped',3);
        await snapshot(1);
        await command65(tree,'0 transferred, 3 skipped',0);
        await snapshot(2);

        corrupt=true;
        await command65('rsync --whole-file '+server+'sub/data /mirror/test.txt',
                        'V7 checksum failed',1);
        assert.equal(flipAt,-1);
        corrupt=false;
        await snapshot('damaged');

        // Size+mtime quick check deliberately misses a same-size, same-time change.
        fs.writeFileSync('pub/sub/data','WORLD!');
        fs.utimesSync('pub/sub/data',1700000000,1700000000);
        await command65(tree,'0 transferred, 3 skipped',0);
        await snapshot('same');
        fs.utimesSync('pub/sub/data',1700000050,1700000050);
        fs.chmodSync('pub/test.txt',0o640);
        await command65(tree,'1 transferred, 2 skipped',1);
        await until('fsck','FSCK OK');
        await snapshot(3);
        return null;
    }
