"""HTTP test of Lua port callbacks without MAME. Requires lupa.lua54."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from lupa.lua54 import LuaRuntime

with tempfile.TemporaryDirectory() as work:
    folder=Path(work)
    for name in ('request','response'):
        os.mkfifo(folder/name,0o600)
    os.environ['BSD65_NETLAB']=work
    server=subprocess.Popen([sys.executable,'netlab/servers.py',str(folder/'files')],stdout=subprocess.PIPE)
    bridge=subprocess.Popen([sys.executable,'netlab/bridge.py',work])
    try:
        assert server.stdout.readline().strip()==b'READY'
        lua=LuaRuntime(encoding=None)
        lua.execute(b"""
        local space={}
        function space:install_read_tap(a,b,n,callback) return callback end
        function space:install_write_tap(a,b,n,callback) return callback end
        manager={machine={devices={[':maincpu']={spaces={program=space}}},time={as_double=os.clock}}}
        dofile('netlab/w5100.lua')
        local function seek(a)
            bsd65_net_wr(0xc0a5,a>>8); bsd65_net_wr(0xc0a6,a&255)
        end
        function put(a,b)
            seek(a)
            for i=1,#b do bsd65_net_wr(0xc0a7,b:byte(i)) end
        end
        function get(a,n)
            seek(a)
            local t={}
            for i=1,n do t[i]=string.char(bsd65_net_rd(0xc0a7)) end
            return table.concat(t)
        end
        bsd65_net_wr(0xc0a4,3)
        """)
        put,get=lua.globals().put,lua.globals().get
        put(0x400,b'\1\1')
        put(0x40c,bytes([127,0,0,1,0,80]))
        put(0x401,b'\4')
        req=b'GET /sample HTTP/1.0\r\nHost: srv.test\r\n\r\n'
        put(0x4000,req)
        put(0x424,len(req).to_bytes(2,'big'))
        put(0x401,b' ')
        pos=0
        data=bytearray()
        for _ in range(100):
            n=int.from_bytes(get(0x426,2),'big')
            if not n and get(0x403,1)==b'\x1c':
                break
            if n:
                k=min(n,2048-pos%2048)
                data+=get(0x6000+pos%2048,k)+get(0x6000,n-k)
                pos+=n
                put(0x428,pos.to_bytes(2,'big'))
                put(0x401,b'@')
        put(0x401,b'\x10')
        assert data.split(b'\r\n\r\n',1)[1]==bytes(range(256))*32
        print('PASS Lua callbacks, FIFO, HTTP and 8192 payload bytes')
    finally:
        for proc in (server,bridge):
            proc.terminate()
            proc.wait()
