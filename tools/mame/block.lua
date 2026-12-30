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
-- Le lanceur BOOTi occupe $0887, également requis par tmpboot.
-- Ne modifier que le noyau reconnu, dans la mémoire de l'invité.
-- Le secteur 1054 contient $4800..$49ff. Le noyau accède au pont
-- directement pour le disque principal et les unités gérées par Lua.
local function hexbytes(hex)
    return (hex:gsub("%x%x", function(pair) return string.char(tonumber(pair,16)) end))
end
local function read_at(offset, size)
    assert(file:seek("set", offset))
    return assert(file:read(size))
end
local cap = read_at(0x87,25)
local needs_cap = cap == hexbytes("2074848d8608c907900ef007c920b006a90860a90460e91760")
local original = hexbytes("c9409015c94eb011290faabdc802c9fed007ad39668543800520b47a8003208008b004a9008006c900d002a9ff")
-- $4802/$4806 BCC/BCS $481e (unité non Disk II)
-- $4819 JSR $7ab4 puis BRA $4828 (Disk II physique)
-- $481e LDA #$b6 / STA $02ff / LDA $02fe / BRA $482d
-- $4828 BCS $482d / LDA #0 / NOP (résultat Disk II)
local patched = hexbytes("c940901ac94eb016290faabdc802c9fed007ad39668543800520b47a800aa9b68dff02adfe028005b003a900ea")
assert(#original==45 and #patched==45)
local booting, routed = false, false
if needs_cap then
    assert(read_at(1054*512,45)==original and read_at(0x86003,3)==hexbytes("208708"),
           "Noyau non reconnu, amorçage interrompu")
    print("BSD65 Lua - compatibilite RAMWorks active")
end
local function boot_read(block,address,data)
    if not booting then return data end
    if block==1054 and address==0x4800 then
        assert(data:sub(1,45)==original)
        routed=true
        return patched..data:sub(46)
    end
    if block==1072 and address==0x8200 then
        -- Ici le noyau exécute déjà le nouveau chemin $481e.
        assert(routed and data:sub(4,6)==hexbytes("208708"))
        for i=1,#cap do space:write_u8(0x886+i,cap:byte(i)) end
        booting=false
        print("BSD65 Lua - detection RAMWorks restauree en $0887")
    end
    return data
end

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
        booting, routed = needs_cap, false
        print("BSD65 Lua - dialogue avec le chargeur OK")
        return 0
    end
    local address, block = word(0x44), word(0x46)
    -- Pascal loads three sectors of a compiler overlay into low RAM.
    -- Permit only these aligned reads outside swap. Never write from low RAM.
    local overlay = op == 1 and block >= 1026 and block < bytes / 512 - 256 and
        (address == 0x0a00 or address == 0x0c00 or address == 0x0e00)
    -- Limiter chaque page à sa propre plage de swap (95 blocs).
    local relative = block - (bytes / 512 - 256)
    local pipe = op == 1 and (
        (address == 0x0b00 and relative >= 64 and relative < 159) or
        (address == 0x0e00 and relative >= 159 and relative < 254))
    if (address < 0x1000 and not pipe and not overlay) or address > 0xbe00 or block >= bytes / 512 then
        return 0x27
    end
    assert(file:seek("set", block * 512))
    if op == 1 then
        local data = assert(file:read(512))
        assert(#data == 512)
        data = boot_read(block,address,data)
        for i = 1, 512 do
            space:write_u8(address + i - 1, data:byte(i))
        end
    elseif op == 2 then
        -- La zone réservée au noyau et aux modules reste en lecture seule.
        if block == 0 or (block >= 1026 and block < 1078)
           or (block >= 65090 and block < 65174)
           or (block >= 65216 and block < 65279) then return 0x2b end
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

-- No host socket bridge in the normal profile.
if os.getenv("BSD65_CS8900")=="1" then
    dofile("tools/mame/netlab/cs8900.lua")
elseif os.getenv("BSD65_NETLAB") then
    dofile("tools/mame/netlab/w5100.lua")
end

-- Pulse the Apple II toggle once, without changing the host keyboard.
-- Release the override immediately so subsequent manual toggles work.
if os.getenv("BSD65_CAPS") ~= "1" then
    local port = manager.machine.ioport.ports[":keyb_special"]
    local caps = port and port.fields["Caps Lock"]
    if caps and caps.toggle and (port:read() & caps.mask) ~= 0 then
        local frames = 0
        caps:set_value(1)
        emu.register_frame_done(function()
            if frames < 2 then
                frames = frames + 1
                if frames == 2 then caps:clear_value() end
            end
        end)
    end
end

-- The accelerator owns the bus but the motherboard receives slot IRQs.
-- Mirror the level, leaving masking, vector fetch and RTI to the W65C02.
local accelerator = manager.machine.devices[":sl2:twarp:tw65c02"]
if accelerator and emu.app_version() == "0.289" then
    local function irq(device)
        local id = device.items["0/m_irq_state"]
        return id and emu.item(id)
    end
    local source = irq(manager.machine.devices[":maincpu"])
    local target = irq(accelerator)
    if source and target and source.size == 1 and target.size == 1 then
        print("BSD65 Lua - TransWarp IRQ bridge")
        local function forward()
            while not bsd65_stop_irq do
                local level = source:read(0)
                target:write(0, level)
                emu.wait(level == 0 and 0.00025 or 0.00001)
            end
        end
        coroutine.wrap(forward)()
    else
        print("BSD65 Lua - TransWarp IRQ state unavailable")
    end
end
