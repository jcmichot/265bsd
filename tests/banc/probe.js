    else {
        try {
            await until('','Welcome to 2.65BSD');
            await until('uname -v',process.env.RELEASE);
            await until('mem',nb+' AUX BANKS / '+(64+nb*64)+' KIB');
            await until('ifconfig 10.0.0.8 255.255.255.0 10.0.0.1','W5100 SLOT 2');
            const records=[];
            for(const task of JSON.parse(process.env.PLAN)) {
                const cmd=task.cmd.replaceAll('@export',process.env.EXPORT);
                console.log('RUN',cmd);
                counts={};
                const begin=cpu.getCycles();
                await until(cmd,'');
                const cycles=cpu.getCycles()-begin;
                const line=screen();
                const answer=line.includes('# '+cmd+'\n')?line.split('# '+cmd+'\n').at(-1):line;
                if(task.expect && !answer.includes(task.expect))throw Error(cmd+'\n'+line);
                if(task.absent && answer.includes(task.absent))throw Error(cmd+'\n'+line);
                if(task.offline)assert.deepEqual(counts,{},cmd+' unexpected network activity');
                if(task.mountd)assert.equal(counts['mountd:'+task.mountd],1,cmd+' mountd port');
                if(process.env.TRACE)console.log(answer);
                const row={...task,cycles,counts};
                console.log('RESULT',JSON.stringify(row));
                records.push(row);
            }
            await until('sync','');
            fs.writeFileSync('post.po',Buffer.from((await sp.getBinary(1)).data));
            fs.writeFileSync('records.json',JSON.stringify(records,null,2));
        } finally { peers.stdin.end(); peers.kill(); }
        return null;
    }
