-- Pilote bloc pour MAME 0.289 et Apple //e Enhanced.
-- Un seul fichier de travail, jamais de chemin fourni par la machine invitée.
local space = assert(manager.machine.devices[":maincpu"].spaces["program"])
local file = assert(io.open("work.po", "r+b"))
local bytes = assert(file:seek("end"))
assert(bytes == 65535 * 512, "Taille de work.po inattendue")
file:seek("set",512)
assert(file:read(2)==string.pack("<I2",1026),"Migration V7 requise")
file:seek("set", 992)
assert(file:read(4) == "B06!", "Signature V7 BSD65 absente")

local function word(address)
    return space:read_u8(address) + 256 * space:read_u8(address + 1)
end

-- Images secondaires fixes. Les disquettes virtuelles sont des .po de 280 blocs.
local media, sizes, writable = {}, {[1]=bytes//512}, {}
local fdmask=0
local function attach(id,name,floppy)
    local f=io.open(name,"r+b")
    local rw=f~=nil
    if not f then f=io.open(name,"rb") end
    if not f then return end
    local length=f:seek("end")
    if not length or length==0 or length%512~=0 or length>65535*512 or
        (floppy and length~=280*512) then
        f:close()
        print("BSD65 Lua - invalid image: "..name)
        return
    end
    media[id],sizes[id],writable[id]=f,length//512,rw
    if floppy then fdmask=fdmask|(1<<(id-64)) end
    print("BSD65 Lua - "..name.." ("..sizes[id].." blocks, "..(rw and "RW" or "RO")..")")
end
for n=2,9 do attach(n,n==2 and "prodos.po" or ("hd"..n..".po"),false) end
for i=0,13 do attach(64+i,"fds"..(1+i//2).."d"..(1+i%2)..".po",true) end
-- Seul le profil horloge en 7 déplace la BOOTi vers le slot 6.
local boot6 = os.getenv and os.getenv("BSD65_BOOT_SLOT") == "6"
local origin
local function transfer()
    local op = space:read_u8(0x42)
    local unit=space:read_u8(0x43)
    if boot6 then
        if op==0 then space:write_u8(0x883,0x60) end
        if unit==0x60 or unit==0xe0 then unit=unit+0x10 end
    end
    if op==6 and unit==0x70 then
        local pref={auto=0,tm=1,via=2,tc=3,mouse=4,poll=5}
        space:write_u8(0x2fc,os.getenv("MOUSE_HZ")=="50" and 50 or 60)
        space:write_u8(0x2fd,pref[os.getenv("EVENTTIMER") or "auto"] or 0)
        -- Fixed destination, independent of the client DMA address.
        space:write_u8(0x2b2,fdmask%256)
        space:write_u8(0x2b3,fdmask//256)
        for n=1,9 do
            local size=sizes[n] or 0
            space:write_u8(0x2b2+2*n,size%256)
            space:write_u8(0x2b3+2*n,size//256)
        end
        return 0
    end
    -- $f0 is the conventional second unit. Subunits 1..7 are
    -- private to the Lua bridge, including with BOOTi in slot six.
    local id=unit==0xf0 and 2 or (unit&15)+2
    local floppy=unit>=64 and unit<78
    if floppy then id=unit end
    if floppy or unit==0xf0 or ((unit&15)>0 and (unit&15)<=7 and
        (unit&0xf0)==(boot6 and 0x60 or 0x70)) then
        local aux=media[id]
        if not aux then return 0x28 end
        if op==7 then return writable[id] and 0 or 0x2b end
        local auxbytes=sizes[id]*512
        if op~=1 and op~=2 then return 0x2b end
        local address,block=word(0x44),word(0x46)
        if address<0x1000 or address>0xbe00 or block*512+512>auxbytes then return 0x27 end
        assert(aux:seek("set",block*512))
        if op==2 then
            if not writable[id] then return 0x2b end
            local data={}
            for i=1,512 do data[i]=string.char(space:read_u8(address+i-1)) end
            assert(aux:write(table.concat(data)))
            assert(aux:flush())
            return 0
        end
        local data=assert(aux:read(512))
        for i=1,512 do space:write_u8(address+i-1,data:byte(i)) end
        return 0
    end
    if unit~=0x70 then return 0x28 end
    -- Temps simule en millisecondes, modulo 2^32.
    if op == 5 then
        local now=manager.machine.time:as_double()
        origin=origin or now
        local elapsed=math.floor(now-origin)
        for i=0,3 do
            space:write_u8(0x2f0+i,elapsed%256)
            elapsed=math.floor(elapsed/256)
        end
        -- Seules les dizaines d'année peuvent être corrigées par l'hôte.
        space:write_u8(0x2f4,tonumber(os.date("%y")))
        return 0
    end
    if op == 4 then
        local ms=math.floor(manager.machine.time:as_double()*1000)%4294967296
        for i=0,3 do
            space:write_u8(0x2f0+i,ms%256)
            ms=math.floor(ms/256)
        end
        return 0
    end
    if op == 3 then
        assert(file:flush())
        return 0
    end
    if op == 0 then
        origin=nil
        print("BSD65 Lua - dialogue avec le chargeur OK")
        return 0
    end
    local address, block = word(0x44), word(0x46)
    -- Seules les deux pages de lecture des tubes résident sous $1000.
    -- Limiter chaque page à sa propre plage de swap (95 blocs).
    local relative = block - (bytes / 512 - 256)
    local pipe = op == 1 and (
        (address == 0x0b00 and relative >= 64 and relative < 159) or
        (address == 0x0e00 and relative >= 159 and relative < 254))
    if (address < 0x1000 and not pipe) or address > 0xbe00 or block >= bytes / 512 then
        return 0x27
    end
    assert(file:seek("set", block * 512))
    if op == 1 then
        local data = assert(file:read(512))
        assert(#data == 512)
        for i = 1, 512 do
            space:write_u8(address + i - 1, data:byte(i))
        end
    elseif op == 2 then
        -- La zone réservée au noyau et aux modules reste en lecture seule.
        if block == 0 or (block >= 1026 and block < 1078)
           or (block >= 65090 and block < 65153)
           or (block >= 65237 and block < 65279) then return 0x2b end
        local data = {}
        for i = 1, 512 do
            data[i] = string.char(space:read_u8(address + i - 1))
        end
        assert(file:write(table.concat(data)))
        assert(file:flush())
    else
        return 1
    end
    return 0
end

local function doorbell(offset, value, mask)
    if value ~= 0xb6 or word(0x8a0) ~= 0x5342 or word(0x8a2) ~= 0x3644 then return end
    local ok, status = pcall(transfer)
    if not ok then
        print("BSD65 Lua - erreur disque", status)
        status = 0x27
    end
    space:write_u8(0x2fe, status)
end

-- Garder une référence vivante après le retour du script d'autoboot.
bsd65_tap = space:install_write_tap(0x2ff, 0x2ff, "bsd65_drive", doorbell)
print("BSD65 Lua - work.po ouvert en lecture/ecriture")
