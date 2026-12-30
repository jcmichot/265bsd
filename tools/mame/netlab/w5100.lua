-- Optional test device at slot 2. Use an EMPTY slot and 128 KiB.
-- No ROM or card firmware required by this device. The host peer is
-- restricted by bridge.py. Keep references across MAME autoboot callbacks.
local dir = assert(os.getenv("BSD65_NETLAB"))
local out = assert(io.open(dir.."/request", "wb"))
local input = assert(io.open(dir.."/response", "rb"))
local ram, mode, addr = {}, 0, 0
local function byte(a) return ram[a] or 0 end
local function word(a) return byte(a)*256+byte(a+1) end
local function block(a,n)
    local t={}
    for i=1,n do t[i]=string.char(byte(a+i-1)) end
    return table.concat(t)
end
local metrics = {}
local function now() return manager.machine.time:as_double() end
local function exchange(base)
    local i=(base-1024)//256
    local cmd=byte(base+1)
    local data=string.char(i)..block(base,48)
    if cmd==32 then data=data..block(16384+i*2048,2048) end
    if cmd==4 then metrics[i]={start=now(),rx=0,tx=0,port=word(base+16)} end
    local m=metrics[i]
    if m and cmd==32 then m.tx=m.tx+((word(base+36)-word(base+34))&65535) end
    assert(out:write(data))
    assert(out:flush())
    local reply=assert(input:read(50))
    assert(#reply==50)
    for k=1,48 do ram[base+k-1]=reply:byte(k) end
    local len=string.unpack(">I2",reply,49)
    if len>0 then
        local payload=assert(input:read(len))
        local pos=word(base+40)
        for k=1,len do ram[24576+i*2048+((pos+k-1)&2047)]=payload:byte(k) end
        if m then m.rx=m.rx+len end
    end
    if m and (cmd==8 or cmd==16) then
        print(string.format("NETLAB socket=%d port=%d rx=%d tx=%d emulated_seconds=%.6f",
            i,m.port,m.rx,m.tx,now()-m.start))
        metrics[i]=nil
    end
end
local function port(offset,v)
    local writing=v~=nil
    local index=offset&3
    if index==0 then
        if writing then mode=v&127 end
        return mode
    elseif index==1 then
        if writing then addr=(addr&255)|(v<<8) end
        return addr>>8
    elseif index==2 then
        if writing then addr=(addr&65280)|v end
        return addr&255
    end
    local a,base=addr,addr&65280
    if mode&2~=0 then addr=(addr+1)&65535 end
    if base==1024 or base==1280 then
        if writing and a==base+2 then ram[a]=byte(a)&(~v);return end
        if writing and a==base+1 then ram[a]=v;exchange(base);return end
        if not writing and a==base+38 and word(a)==0 and
           (byte(base+3)==23 or byte(base+3)==34) then exchange(base) end
    end
    if writing then ram[a]=v end
    return byte(a)
end
local space=manager.machine.devices[":maincpu"].spaces["program"]
bsd65_net_rd=space:install_read_tap(0xc0a4,0xc0a7,"bsd65_net_rd",
    function(offset,data,mask) return port(offset,nil) end)
bsd65_net_wr=space:install_write_tap(0xc0a4,0xc0a7,"bsd65_net_wr",
    function(offset,data,mask) port(offset,data) end)
print("BSD65 W5100 lab on slot 2")
