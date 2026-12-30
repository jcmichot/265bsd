-- 2.65BSD / MAME 0.289. All traffic goes through the CS8900A in slot 5.
-- Slot 2 exposes the indirect socket interface used by the 65C02 clients.
local space=manager.machine.devices[":maincpu"].spaces["program"]
local function rd(i) return space:read_u8(0xc0d0+i) end
local function wr(i,v) space:write_u8(0xc0d0+i,v&255) end
local function out16(i,v) wr(i,v);wr(i+1,v>>8) end
local function pp(i,v)
    out16(10,i)
    if v then out16(12,v); return end
    local low=rd(12)
    return low|(rd(13)<<8)
end
assert(pp(0)==0x630e,"CS8900A missing from slot 5")
local function transmit(frame)
    local n=math.max(60,(#frame+1)&~1)
    out16(4,0xc0);out16(6,n)
    if pp(0x138)&0x100==0 then return false end
    for i=1,n do wr((i-1)&1,frame:byte(i) or 0) end
    return true
end
local function receive()
    if pp(0x124)&0x100==0 then return end
    -- MAME consumes status and length high first, payload low first.
    rd(1);rd(0)
    local high=rd(1)
    local n=high*256+rd(0)
    if n<14 or n>1520 then return end
    local bytes={}
    for i=1,n do bytes[i]=string.char(rd((i-1)&1)) end
    return table.concat(bytes)
end
local function u16(v) return string.pack(">I2",v&65535) end
local function u32(v) return string.pack(">I4",v&0xffffffff) end
local function num(s,i) return (string.unpack(">I2",s,i)) end
local function checksum(s)
    if #s%2~=0 then s=s.."\0" end
    local sum=0
    for i=1,#s,2 do sum=sum+num(s,i) end
    while sum>65535 do sum=(sum&65535)+(sum>>16) end
    return (~sum)&65535
end
local mem,channels,cache={},{},{}
local closing={}
local function byte(a) return mem[a] or 0 end
local function word(a) return byte(a)*256+byte(a+1) end
local function put(a,v) mem[a]=(v>>8)&255;mem[a+1]=v&255 end
local function block(a,n)
    local t={}
    for i=1,n do t[i]=string.char(byte(a+i-1)) end
    return table.concat(t)
end
local zero,bcast=u32(0),u32(-1)
local all=string.rep("\255",6)
local function mac() return block(9,6) end
local function ip() return block(15,4) end
local function now() return manager.machine.time:as_double() end
local function arp(op,dst,target)
    transmit(dst..mac()..u16(0x806)..u16(1)..u16(0x800).."\6\4"..u16(op)..
        mac()..ip()..(op==1 and string.rep("\0",6) or dst)..target)
end
local function hop(dest)
    local function int(a) return (string.unpack(">I4",a)) end
    if dest==bcast or ((int(ip())~int(dest))&int(block(5,4)))==0 then return dest end
    return block(1,4)
end
local ident=0
local function pseudo(src,dst,proto,n)
    return src..dst.."\0"..string.char(proto)..u16(n)
end
local function sendIP(dest,proto,data)
    local route=hop(dest)
    local dst=dest==bcast and all or cache[route]
    if not dst then arp(1,all,route);return false end
    ident=ident+1
    local h="\69\0"..u16(20+#data)..u16(ident)..u16(0x4000)..string.char(64,proto)
    local ends=ip()..dest
    return transmit(dst..mac()..u16(0x800)..h..u16(checksum(h.."\0\0"..ends))..ends..data)
end
local function queue(c,data)
    local b=c.base
    local p=word(b+42)
    if #data+word(b+38)>2048 then return false end
    for j=1,#data do mem[0x6000+(b-1024)*8+((p+j-1)&2047)]=data:byte(j) end
    put(b+42,p+#data);put(b+38,word(b+38)+#data)
    return true
end
local function tcp(c,flags,data)
    local opt=flags==2 and "\2\4\2\0" or "" -- MSS 512
    local h=u16(c.port)..u16(c.remote)..u32(c.seq)..u32(c.ack)..
        string.char(#opt==0 and 80 or 96,flags)..u16(2048-word(c.base+38))
    local tail="\0\0"..opt..data
    local sum=checksum(pseudo(ip(),c.dest,6,#h+2+#tail)..h.."\0\0"..tail)
    return sendIP(c.dest,6,h..u16(sum)..tail)
end
local function retry(c)
    local b=c.base
    if c.count>=6 then
        mem[b+2]=byte(b+2)|8;mem[b+3]=0;c.pending=nil;return
    end
    c.count=c.count+1;c.due=now()+0.7
    if c.udp then
        local d=c.pending
        if sendIP(c.dest,17,u16(c.port)..u16(c.remote)..u16(#d+8)..u16(0)..d) then
            c.pending=nil;mem[b+2]=byte(b+2)|16
        end
    else tcp(c,c.flags,c.pending) end
end
local function incoming(c,src,dst,proto,d)
    local b=c.base
    if #d<8 or num(d,3)~=c.port then return end
    if c.udp then
        if c.port~=68 and (src~=c.dest or num(d,1)~=c.remote) then return end
        if proto~=17 or num(d,5)~=#d or (dst~=ip() and dst~=bcast and c.port~=68) then return end
        if num(d,7)~=0 and checksum(pseudo(src,dst,17,#d)..d)~=0 then return end
        queue(c,src..d:sub(1,2)..u16(#d-8)..d:sub(9));return
    end
    if proto~=6 or #d<20 or src~=c.dest or dst~=ip() or num(d,1)~=c.remote then return end
    if checksum(pseudo(src,dst,6,#d)..d)~=0 then return end
    local seq,ack=string.unpack(">I4I4",d,5)
    local size,flags=(d:byte(13)>>4)*4,d:byte(14)
    -- FTP STOR closes the data channel before the server replies with FIN.
    -- Acknowledge it even after the guest has reused the hardware socket.
    if c.expires then
        if flags&1~=0 and seq==c.ack then
            c.ack=(seq+1)&0xffffffff
            tcp(c,16,"")
        end
        return
    end
    if size<20 or size>#d then return end
    if flags&4~=0 then mem[b+3]=0;mem[b+2]=byte(b+2)|8;c.pending=nil;return end
    if mem[b+3]==0x15 then
        if flags&18~=18 or ack~=(c.seq+1)&0xffffffff then return end
        c.seq=ack;c.ack=(seq+1)&0xffffffff;c.pending=nil;mem[b+3]=23
        tcp(c,16,"");return
    end
    if c.pending and flags&16~=0 and ack==((c.seq+#c.pending)&0xffffffff) then
        c.seq=ack;c.pending=nil;mem[b+2]=byte(b+2)|16
    end
    local data=d:sub(size+1)
    if #data>0 or flags&3~=0 then
        if seq==c.ack and queue(c,data) then
            c.ack=(seq+#data+(flags&1))&0xffffffff
            if flags&1~=0 then mem[b+3]=28 end
        end
        tcp(c,16,"")
    end
end
local function poll()
    for i,c in pairs(closing) do if now()>c.expires then closing[i]=nil end end
    for _=1,4 do
        local f=receive()
        if not f then break end
        local typ=num(f,13)
        if typ==0x806 and #f>=42 and f:sub(39,42)==ip() then
            local peer=f:sub(29,32)
            cache[peer]=f:sub(23,28)
            if num(f,21)==1 and ip()~=zero then arp(2,cache[peer],peer) end
            for _,c in pairs(channels) do
                if c.pending and hop(c.dest)==peer then c.due=0 end
            end
        elseif typ==0x800 and #f>=34 and f:byte(15)==69 then
            local n=num(f,17)
            if n>=20 and n<=#f-14 and num(f,21)&0x3fff==0 and checksum(f:sub(15,34))==0 then
                for _,c in pairs(closing) do
                    incoming(c,f:sub(27,30),f:sub(31,34),f:byte(24),f:sub(35,14+n))
                end
                for _,c in pairs(channels) do
                    incoming(c,f:sub(27,30),f:sub(31,34),f:byte(24),f:sub(35,14+n))
                end
            end
        end
    end
    for _,c in pairs(channels) do if c.pending and now()>=c.due then retry(c) end end
end
local function command(b,cmd)
    local c=channels[b]
    if cmd==1 then
        for i=32,47 do mem[b+i]=0 end
        put(b+32,2048)
        c={base=b,port=word(b+4),udp=byte(b)==2,seq=math.random(1,0x7fffffff),ack=0}
        channels[b]=c;mem[b+3]=c.udp and 34 or 19
    elseif cmd==8 or cmd==16 then
        if c and not c.udp and (byte(b+3)==23 or byte(b+3)==28) then
            tcp(c,17,"")
            if byte(b+3)==23 then
                c.seq=(c.seq+1)&0xffffffff
                c.expires=now()+5
                closing[b]=c
            end
        end
        mem[b+3]=0;channels[b]=nil
    elseif c and (cmd==4 or cmd==32) then
        c.dest=block(b+12,4);c.remote=word(b+16);c.count=0
        if cmd==4 then mem[b+3]=21;c.flags=2;c.pending=""
        else
            local p,q=word(b+34),word(b+36)
            local n=(q-p)&65535
            if n>2048 then mem[b+2]=8;return end
            local start=0x4000+(b-1024)*8
            local k=math.min(n,2048-(p&2047))
            c.pending=block(start+(p&2047),k)..block(start,n-k)
            put(b+34,q);c.flags=24
        end
        retry(c)
    elseif c and cmd==64 then
        put(b+38,word(b+42)-word(b+40))
        if not c.udp then tcp(c,16,"") end
    else mem[b+2]=8 end
end
local addr,mode=0,0
local function port(offset,v)
    local i=offset&3
    if i==0 then
        if v then
            mode=v&127
            if v&128~=0 then mem={};channels={};cache={} end
        end
        return mode
    elseif i==1 then
        if v then addr=(addr&255)|(v<<8) end
        return addr>>8
    elseif i==2 then
        if v then addr=(addr&65280)|v end
        return addr&255
    end
    local a=addr
    if mode&2~=0 then addr=(addr+1)&65535 end
    local b=a&0xff00
    if b==1024 or b==1280 then
        if v and a==b+1 then command(b,v);return end
        if v and a==b+2 then mem[a]=byte(a)&~v;return end
        if not v and (a==b+2 or a==b+3 or a==b+38) then poll() end
    end
    if v then
        mem[a]=v
        if a==14 then
            for k=0,4,2 do pp(0x158+k,byte(9+k)+256*byte(10+k)) end
            pp(0x104,0xd00);pp(0x112,0xc0)
        end
    end
    return byte(a)
end
bsd65_cs_rd=space:install_read_tap(0xc0a4,0xc0a7,"bsd65_cs_rd",function(a) return port(a) end)
bsd65_cs_wr=space:install_write_tap(0xc0a4,0xc0a7,"bsd65_cs_wr",function(a,v) port(a,v) end)
emu.register_frame_done(poll)
print("2.65BSD: CS8900A slot 5, socket adapter slot 2")
