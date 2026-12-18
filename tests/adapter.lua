-- Test avec le vrai pilote et un adaptateur local à la place du tap MAME.
-- Chaque échange contient la page zéro pertinente et les 512 octets du bloc.
local ram, tap = {}, nil
local space = {}
function space:read_u8(a) return ram[a] or 0 end
function space:write_u8(a, b) ram[a] = b end
function space:install_write_tap(a,b,name,fn)
    assert(a == 0x2ff and b == a)
    tap = fn
    return fn
end
manager = {machine={devices={[":maincpu"]={spaces={program=space}}}}}
print = function(...) io.stderr:write(table.concat({...}," "), "\n") end
os.date=function()return '24' end
dofile('block.lua')
while true do
    local msg=io.stdin:read(522)
    if not msg then break end
    assert(#msg == 522)
    for i=0,5 do ram[0x42+i]=msg:byte(i+1) end
    for i=0,3 do ram[0x8a0+i]=msg:byte(i+7) end
    local ptr=ram[0x44]+256*ram[0x45]
    if ram[0x42]~=0 then
        for i=0,511 do ram[ptr+i]=msg:byte(i+11) end
    end
    if ram[0x42]==4 or ram[0x42]==5 then local ms=string.unpack("<I4",msg,11);manager.machine.time={as_double=function()return ms/1000 end} end
    ram[0x2fe]=40
    tap(0x2ff,182,255)
    local result={string.char(ram[0x2fe])}
    for i=0,511 do result[#result+1]=string.char(ram[ptr+i] or 0) end
    if ram[0x42]==6 then
        result[22]=string.char(ram[0x2fc])
        result[23]=string.char(ram[0x2fd])
    end
    io.stdout:write(table.concat(result))
    io.stdout:flush()
end
