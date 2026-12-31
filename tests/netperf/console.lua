
local m=manager.machine
local s=m.devices[':maincpu'].spaces.program
-- Profile the resident overlay gate in emulated time, including disk staging.
local activeRead, op, slot
local cpu=m.devices[":maincpu"]
if os.getenv("PROFILE")=="1" then
local sites={
{32941,32771,"nfsread","transfer"},
{36763,32771,"nfsread","transfer"},
{36942,32771,"nfsread","transfer"},
{37207,32771,"nfsread","transfer"},
{37317,32771,"nfsread","transfer"},
{33014,32880,"nfsread","stage"},
{33171,32880,"nfsread","stage"},
{37385,32880,"nfsread","stage"},
{34865,32947,"nfsread","chunk"},
{36460,32947,"nfsread","chunk"},
{34833,33525,"nfsread","sendbuf"},
{34914,33885,"nfsread","recvbuf"},
{35630,34683,"nfsread","n3RPC"},
{35696,34683,"nfsread","n3RPC"},
{36232,34683,"nfsread","n3RPC"},
{37151,36631,"nfsread","remoteReadRange"},
{32941,32771,"smbread","transfer"},
{38092,32771,"smbread","transfer"},
{38271,32771,"smbread","transfer"},
{38646,32771,"smbread","transfer"},
{38713,32771,"smbread","transfer"},
{38764,32771,"smbread","transfer"},
{33014,32880,"smbread","stage"},
{33171,32880,"smbread","stage"},
{38867,32880,"smbread","stage"},
{37539,32947,"smbread","chunk"},
{37686,32947,"smbread","chunk"},
{34673,33525,"smbread","sendbuf"},
{34371,33885,"smbread","recvbuf"},
{35416,34599,"smbread","exchange"},
{35728,34599,"smbread","exchange"},
{38568,36953,"smbread","remoteReadRange"},
{35472,35310,"cnfsrdr","transfer"},
{38212,35310,"cnfsrdr","transfer"},
{38382,35310,"cnfsrdr","transfer"},
{38630,35310,"cnfsrdr","transfer"},
{38730,35310,"cnfsrdr","transfer"},
{35539,35427,"cnfsrdr","stage"},
{35685,35427,"cnfsrdr","stage"},
{38800,35427,"cnfsrdr","stage"},
{37614,35478,"cnfsrdr","chunk"},
{36995,36222,"cnfsrdr","n3RPC"},
{37477,36222,"cnfsrdr","n3RPC"},
{38130,36222,"cnfsrdr","n3RPC"},
{38580,37751,"cnfsrdr","remoteReadRange"},
{35752,35590,"csmbrdr","transfer"},
{40671,35590,"csmbrdr","transfer"},
{40841,35590,"csmbrdr","transfer"},
{41195,35590,"csmbrdr","transfer"},
{41250,35590,"csmbrdr","transfer"},
{41290,35590,"csmbrdr","transfer"},
{35852,35707,"csmbrdr","stage"},
{35998,35707,"csmbrdr","stage"},
{41396,35707,"csmbrdr","stage"},
{36804,35758,"csmbrdr","chunk"},
{39749,35758,"csmbrdr","chunk"},
{39922,35758,"csmbrdr","chunk"},
{37139,36464,"csmbrdr","sendData"},
{37186,36546,"csmbrdr","take"},
{37358,36546,"csmbrdr","take"},
{39821,36546,"csmbrdr","take"},
{39856,36546,"csmbrdr","take"},
{38013,37080,"csmbrdr","exchange"},
{38318,37080,"csmbrdr","exchange"},
{41127,39164,"csmbrdr","remoteReadRange"},
{30650,32032,"bulkdd","readInput"},
{37074,32032,"bulkdd","readInput"},
{30624,33697,"bulkdd","report"},
{31306,33697,"bulkdd","report"},
{35491,33697,"bulkdd","report"},
{36624,33697,"bulkdd","report"},
{37439,33697,"bulkdd","report"},
{37785,33697,"bulkdd","report"},
}
-- Elapsed time between a verified JSR and its return. Inclusive totals
-- overlap. Gate by protocol because the four readers share code addresses.
local costs, counts = {}, {}
netTaps={}
function costReport()
    for name,value in pairs(costs) do print("COST",name,counts[name],value) end
    costs,counts={},{}
end
for _,site in ipairs(sites) do
    local pc,target,file,name=table.unpack(site)
    local since
    local function watch(at,callback)
        table.insert(netTaps,s:install_read_tap(at,at,"cost"..at..file,function(addr,data)
            if cpu.state.PC.value==addr or cpu.state.PC.value==addr+1 then callback(data) end
        end))
    end
    watch(pc,function(data)
        if data~=32 then return end
        if file=="bulkdd" then
            if activeRead then return end
        elseif not activeRead or op~=140 or (slot==1)~=(file:find("smb")~=nil) then return end
        if s:read_u16(pc+1)==target then since=m.time:as_double() end
    end)
    watch(pc+3,function()
        if not since then return end
        costs[name]=(costs[name] or 0)+(m.time:as_double()-since)
        counts[name]=(counts[name] or 0)+1
        since=nil
    end)
end
else
    function costReport() end
end
gateStart=s:install_read_tap(0x67cf,0x67cf,"fill-start",function(addr,data)
 if cpu.state.PC.value==addr or cpu.state.PC.value==addr+1 then
   activeRead=m.time:as_double()
   op=s:read_u8(0x67e6)
   slot=s:read_u8(0xe0f0)
 end
end)
gateEnd=s:install_read_tap(0x682a,0x682a,"fill-end",function(addr,data)
 if activeRead and (cpu.state.PC.value==addr or cpu.state.PC.value==addr+1) then
   print("FILL",slot,op,m.time:as_double()-activeRead)
   activeRead=nil
 end
end)
local queue=""
local function post(line) queue=queue..line end
diagKey=s:install_read_tap(0xc000,0xc000,"testkeyboard",function(a,v) if #queue>0 then return queue:byte(1)+128 end end)
local function ack(a,v) if #queue>0 then queue=queue:sub(2) end end
diagAck=s:install_read_tap(0xc010,0xc010,"testack",ack)
diagAckW=s:install_write_tap(0xc010,0xc010,"testackw",ack)
local jobs={"mkdir /smb","mkdir /nfs","mount -t smbxfs -o ro,guest //192.168.65.1/share /smb","mount -t nfs -o ro 192.168.65.1:892/export /nfs","dd if=/smb/FLASHTEL.PNG of=/dev/null bs=1m status=progress","dd if=/nfs/FLASHTEL.PNG of=/dev/null bs=1m status=progress","dd if=/smb/FLASHTEL.PNG of=/tmp/a bs=1m status=progress","dd if=/nfs/FLASHTEL.PNG of=/tmp/b bs=1m status=progress"}
if os.getenv("VERIFY")=="1" then
    table.insert(jobs,"cksum /tmp/a")
    table.insert(jobs,"cksum /tmp/b")
end
local stop={}
local function screen()
 if s:read_u8(0xc013)>=128 or s:read_u8(0xc018)>=128 then return {} end
 local r={}
 for y=23,0,-1 do
  local a=0x400+(y%8)*128+(y//8)*40
  local aux={}
  s:write_u8(0xc003,0)
  for x=0,39 do aux[x]=s:read_u8(a+x)%128 end
  s:write_u8(0xc002,0)
  local l=''
  for x=0,39 do l=l..string.char(aux[x],s:read_u8(a+x)%128) end
  l=l:gsub('%c',' '):match('^%s*(.-)%s*$')
  table.insert(r,1,l)
 end
 return r
end
local index,last,login=0,0,0
local function report(...) print(...);io.stdout:flush() end
local scan=0
emu.register_frame_done(function()
 local sec=m.time:as_double()
 if bsd65_stop_irq then m:exit();return end
 if sec<scan then return end
 scan=sec+0.015
 if sec<6 then return end
 if not picked then m.natkeyboard:post("1");picked=sec;return end
 if not skipped and sec>picked+2 then m.natkeyboard:post("X");skipped=true end
 if #queue>0 or sec-last<0.03 then return end
 local lines=screen()
 while #lines>0 and lines[#lines]=="" do table.remove(lines) end
 local bottom=lines[#lines] or ""
 if login==0 and bottom:find('login:') then report(table.concat(lines,"|"));post("root\r");login=1;return end
 if login==1 and bottom:find("Password:") then post("root\r");login=2;return end
 if stop[index] and sec-last>stop[index] then post(string.char(26));stop[index]=nil;report("STOP",sec);return end
 if (index==99) and sec-last<1.3 then return end
 if (index==99) and sec-last>=1.3 then bottom="# _" end
 
 if sec-last<0.25 then return end
 if login==2 and sec>last+350 and not stuck then report("STUCK",table.concat(lines,"|"));stuck=true end
 if login==2 and bottom:match("[#$] _$") then
 costReport()
 report("END",index,sec,table.concat(lines,"|"))
 index=index+1
 if not jobs[index] then report("COMPLETE",sec);diagKey:remove();diagAck:remove();diagAckW:remove();bsd65_stop_irq=true;return end
 last=sec;report("JOB",index,sec,jobs[index])
 post(jobs[index].."\r")
 end
end)
