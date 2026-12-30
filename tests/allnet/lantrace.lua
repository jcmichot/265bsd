-- Only for slot 5, bank 2. A pointer write starts a new MMU transfer.
-- The four-byte controller header precedes Ethernet, IPv4 and ICMP.
-- Record the low sequence byte at offset 45. Ignore non-IPv4 packets.
local function watch(direction,install)
 local pos,ipv4,icmp=0,false,false
 local function reset() pos=0;ipv4=false;icmp=false end
 local pointer=s:install_write_tap(0xc0d7,0xc0d7,"pointer"..direction,reset)
 local function data(_,v)
  if pos==16 then ipv4=v==8 end
  if pos==17 then ipv4=ipv4 and v==0 end
  if pos==27 then icmp=v==1 end
  if pos==45 and ipv4 and icmp then
   print(direction,v,m.time:as_double())
  end
  pos=pos+1
 end
 return {pointer,install(s,0xc0d8,0xc0d8,"icmp"..direction,data)}
end
lanTraceRX=watch("RX",s.install_read_tap)
lanTraceTX=watch("TX",s.install_write_tap)
