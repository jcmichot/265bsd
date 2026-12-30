-- Minimal W5100 indirect register and DHCP fixture, not a network backend.
-- The 65C02 driver still performs the complete register and UDP exchange.
local regs,addr,mode={},0,0
local base=0xc0a4
local function get16(p) return (regs[p] or 0)*256+(regs[p+1] or 0) end
local function put16(p,v) regs[p]=v>>8;regs[p+1]=v&255 end
local function fill(p,data)
 for i,b in ipairs(data) do regs[p+i-1]=b end
end
local received=0
local function command(op)
 if op==1 then
  received=0;put16(0x424,0);put16(0x428,0);put16(0x426,0)
  regs[0x403]=0x22
  put16(0x420,2048)
 elseif op==16 then regs[0x403]=0
 elseif op==64 then put16(0x426,received-get16(0x428))
 elseif op==32 then
  local tx=0x4000+get16(0x424)-300
  local rx=0x6000+received
  local kind=regs[tx+242]
  print("DHCP request type",kind)
  if regs[tx+12]==10 then assert(regs[tx+243]==55);print("RENEW",regs[0x40c],regs[0x40f]) end
  assert(kind==1 or kind==3)
  fill(rx,{10,23,1,1,0,67,1,44})
  for i=0,299 do regs[rx+8+i]=regs[tx+i] end
  regs[rx+8]=2
  fill(rx+24,{10,23,1,123})
  fill(rx+248,{53,1,kind==1 and 2 or 5,54,4,10,23,1,1,
    1,4,255,255,255,0,3,4,10,23,1,1,6,4,10,23,1,53,51,4,0,0,0,24,58,4,0,0,0,8,59,4,0,0,0,18,255})
  received=received+308
  put16(0x426,308)
  regs[0x402]=16
 end
 regs[0x401]=0
end
wizR=s:install_read_tap(base,base+3,"wizread",function(a,v)
 if a==base then return mode elseif a==base+1 then return addr>>8 elseif a==base+2 then return addr&255 end
 local r=regs[addr] or 0
 if mode&2~=0 then addr=(addr+1)&65535 end
 return r
end)
wizW=s:install_write_tap(base,base+3,"wizwrite",function(a,v)
 if a==base then
  mode=v&127
  if v==128 then regs={};received=0 end
 elseif a==base+1 then addr=(v<<8)|(addr&255)
 elseif a==base+2 then addr=(addr&65280)|v
 else
  regs[addr]=v
  if addr==0x401 then command(v) end
  if addr==18 then print("SIPR",regs[15],regs[16],regs[17],regs[18]) end
  if mode&2~=0 then addr=(addr+1)&65535 end
 end
end)
