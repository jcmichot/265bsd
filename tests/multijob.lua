-- Append to block.lua. Set X80_TEST=twarp for accelerated tests or four for the four-slot case.

local m=manager.machine
local s=m.devices[':maincpu'].spaces.program
local queue=""
local function post(line) queue=queue..line end
diagKey=s:install_read_tap(0xc000,0xc000,"testkeyboard",function(a,v) if #queue>0 then return queue:byte(1)+128 end end)
local function ack(a,v) if queue:byte(1)==26 then print("ACK",m.time:as_double(),string.format("%x",m.devices[":maincpu"].state.PC.value)) end; if #queue>0 then queue=queue:sub(2) end end
diagAck=s:install_read_tap(0xc010,0xc010,"testack",ack)
diagAckW=s:install_write_tap(0xc010,0xc010,"testackw",ack)
local jobs={"cksum /bin/dd","dd if=/usr/local/265BSD/APPLESOFT.TXT of=/tmp/sample bs=512","jobs","bg 1","bg 2","jobs","fg 2","fg 1","cksum /tmp/sample","jobs","grep XYZ /usr/local/265BSD/TECH.TXT","jobs","fg"}
local stop={[1]=3,[2]=2.4,[11]=2}
local mode=os.getenv("X80_TEST")
if mode=="twarp" then stop={[1]=1.25,[2]=0.9,[11]=0.8} end
if mode=="four" then
 jobs={"cksum /bin/dd","cksum /bin/cksum","cksum /bin/ls","cksum /bin/grep",
       "jobs","bg %1","bg %2","bg %3","bg %4","jobs","echo ok"}
 stop={[1]=1,[2]=0.85,[3]=1,[4]=1}
end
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
 -- Background jobs may have replaced the prompt. Send actual keys
 -- during execution to exercise the IRQ-to-shell handoff.
 if mode=="four" then
  if index>=6 and index<=8 then
   if sec-last<0.6 then return end
   bottom="# _"
  end
  if index==9 and sec-last<155 then return end
 elseif index==4 or index==5 then
  if sec-last<1.38 then return end
  bottom="# _"
 end
 if sec-last<0.25 then return end
 if login==2 and sec>last+40 and not stuck then report("STUCK",table.concat(lines,"|"));stuck=true end
 if login==2 and bottom:match("[#$] _$") then
 report("END",index,sec,table.concat(lines,"|"))
 index=index+1
 if not jobs[index] then report("COMPLETE",sec);diagKey:remove();diagAck:remove();diagAckW:remove();bsd65_stop_irq=true;return end
 last=sec;report("JOB",index,sec,jobs[index])
 post(jobs[index].."\r")
 end
end)
