"""Offline MAME bus double. Exercise the actual Lua adapter with Ethernet frames."""
from lupa.lua54 import LuaRuntime
from pathlib import Path
import struct
from socket import inet_aton as addr
# Offline packet encoding never needs host interface or route discovery.
from scapy.config import conf
import scapy.interfaces
conf.ifaces.reload=lambda: None
conf.route_autoload=False
conf.route6_autoload=False
from scapy.layers.l2 import Ether,ARP
from scapy.layers.inet import IP,UDP,TCP

lua=LuaRuntime(encoding=None)
lua.execute(b"""
local pp={[0]=14,[1]=99,[312]=0,[313]=1}
local s,io,ptr,buf,rx={}, {},0,"",""
manager={machine={devices={[':maincpu']={spaces={program=s}}},time={as_double=function()return 0 end}}}
emu={register_frame_done=function(fn) poll=fn end}
function s:install_read_tap(a,b,n,fn) return fn end
function s:install_write_tap(a,b,n,fn) return fn end
frames={}
function s:write_u8(a,v)
    local i=a-0xc0d0
    assert(i>=0 and i<16)
    io[i]=v
    if i==11 then ptr=io[10]+256*v
    elseif i==12 or i==13 then pp[ptr+i-12]=v
    elseif i<2 then
        assert(i==#buf%2)
        buf=buf..string.char(v)
        if #buf==io[6]+io[7]*256 then
            assert(pp[274]==192 and pp[261]==13)
            table.insert(frames,buf);buf=""
        end
    end
end
function s:read_u8(a)
    local i=a-0xc0d0
    if i<2 then
        assert(i==((rxidx<4 and 1 or 0)~(rxidx%2)))
        rxidx=rxidx+1
        local v=rx:byte(rxidx)
        if rxidx==#rx then rx="" end
        return v
    end
    if ptr==292 then return (#rx>0 and i==13) and 1 or 0 end
    return pp[ptr+i-12] or 0
end
function inbound(frame)
    rx=string.pack(">I2I2",256,#frame)..frame;rxidx=0;poll()
    assert(#rx==0)
end
function take() return table.remove(frames,1) end
""")
lua.execute(Path('netlab/cs8900.lua').read_bytes())
lua.execute(b"""
bsd65_cs_wr(0xc0a4,3)
function seek(a) bsd65_cs_wr(0xc0a5,a>>8); bsd65_cs_wr(0xc0a6,a&255) end
function write(a,b)
    seek(a)
    for i=1,#b do bsd65_cs_wr(0xc0a7,b:byte(i)) end
end
function read(a,n)
    seek(a)
    local t={}
    for i=1,n do t[i]=string.char(bsd65_cs_rd(0xc0a7)) end
    return table.concat(t)
end
""")
bus=lua.globals()
def word(x): return struct.pack('!H',x)
def reg(a): return int.from_bytes(bus.read(a,2),'big')
def frame():
    f=Ether(bus.take())
    if IP in f:
        ip=f[IP]
        assert ip.chksum==IP(bytes(IP(bytes(ip),chksum=None))).chksum
        if TCP in ip:
            value=ip[TCP].chksum
            del ip[TCP].chksum
            assert IP(bytes(ip))[TCP].chksum==value
    return f
client,host='192.0.2.65','192.0.2.1'
mac,peer='02:65:02:00:00:65','02:00:00:00:00:01'
def inject(payload):
    bus.inbound(bytes(Ether(src=peer,dst=mac)/IP(src=host,dst=client)/payload))
def connect(b,port,kind=1):
    bus.write(b+4,word(68 if port==67 else 50000))
    bus.write(b,bytes([kind,1]))
    bus.write(b+12,addr(host if port!=67 else '255.255.255.255')+word(port))
    if kind==1:bus.write(b+1,b'\4')
def send(b,data):
    p=reg(b+36)
    bus.write(16384+8*(b-1024)+p,data)
    bus.write(b+36,word(p+len(data)))
    bus.write(b+1,b' ')
def arp():
    assert frame()[ARP].pdst==host
    bus.inbound(bytes(Ether(src=peer,dst=mac)/ARP(op=2,hwsrc=peer,psrc=host,hwdst=mac,pdst=client)))
