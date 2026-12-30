    else {
        try {
            await until('','Welcome to 2.65BSD');
            await until('uname -v',process.env.RELEASE);
            if(['0.27.40','0.27.41'].includes(process.env.RELEASE))
                await until('sysctl kern.osrelease','kern.osrelease: '+process.env.RELEASE);
            const usable=process.env.VERSION==="2"?9:nb===7?4:nb>31?nb-23:nb>8?8:nb; await until('mem',usable+' AUX BANKS / '+(64+usable*64)+' KIB');
            await until('ifconfig 10.0.0.8 255.255.255.0 10.0.0.1','W5100 SLOT 2');
            const records=[];
            for(const task of JSON.parse(process.env.PLAN)) {
                const cmd=task.cmd.replaceAll('@export',process.env.EXPORT);
                console.log('RUN',cmd);
                counts={};
                profile=task.proto?{reads:0,writes:0,commits:0,local:!task.burst,write:wordAt(wordAt(0x6524)+14),burst:task.burst||0x8520,v7:0,network:0,calls:0}:null;
                if(task.proto?.startsWith('null'))profile.nullBytes=[];
                const begin=cpu.getCycles();
                await until(cmd,'');
                const cycles=cpu.getCycles()-begin;
                console.log('POOL',wordAt(0xf8ec),wordAt(0xf8ea));
                if(task.proto?.startsWith('null')){
                    assert.deepEqual(Buffer.from(profile.nullBytes),fs.readFileSync(process.env.EXPORT+'/f32'));
                    assert.equal(profile.writes,0);
                    console.log('NULL VERIFIED',profile.nullBytes.length);
                }
                const line=screen();
                const answer=line.includes('# '+cmd+'\n')?line.split('# '+cmd+'\n').at(-1):line;
                if(task.expect && !answer.includes(task.expect))throw Error(cmd+'\n'+line);
                if(task.absent && answer.includes(task.absent))throw Error(cmd+'\n'+line);
                if(task.offline)assert.deepEqual(counts,{},cmd+' unexpected network activity');
                if(task.mountd)assert.equal(counts['mountd:'+task.mountd],1,cmd+' mountd port');
                if(process.env.TRACE)console.log(answer);
                if(profile && profile.prefetch)console.log("AUX stores during prefetch",profile.prefetch);
                if(profile && profile.bulk)console.log("AUX bulk sectors",profile.bulk);
                if(profile)console.log("leaf links and metadata writes",profile.links,profile.syncs);
                const {v7,network,calls,reads,writes,superWrites,commits}=profile||{};if(profile)assert.ok(!profile.busy);profile=null;const row={...task,cycles,counts,v7,network,calls,reads,writes,superWrites,commits};
                console.log('RESULT',JSON.stringify(row));
                records.push(row);
            }
            await until('sync','');
            fs.writeFileSync('post.po',Buffer.from((await sp.getBinary(1)).data));
            fs.writeFileSync('records.json',JSON.stringify(records,null,2));
        } finally { peers.stdin.end(); peers.kill(); }
        return null;
    }
