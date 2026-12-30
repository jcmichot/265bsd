
local m=manager.machine
local s=m.devices[':maincpu'].spaces.program
local queue=""
local function post(line) queue=queue..line end
diagKey=s:install_read_tap(0xc000,0xc000,"testkeyboard",function(a,v) if #queue>0 then return queue:byte(1)+128 end end)
local function ack(a,v) if #queue>0 then queue=queue:sub(2) end end
diagAck=s:install_read_tap(0xc010,0xc010,"testack",ack)
diagAckW=s:install_write_tap(0xc010,0xc010,"testackw",ack)
local jobs={
 "ifconfig",
 "ping 192.0.2.7",
 "ping -c 3 -i .25 192.0.2.7",
 "ping -f -c 5 192.0.2.7",
 "ping -f -i 2 192.0.2.7",
 "ping -c 2 -i 0 192.0.2.7",
 "ping -i 1.5 -c 2 test.example",
 "rsync --list-only 192.0.2.7::pub/",
 "ftp 192.0.2.7 get note copy",
 "cat copy",
 "ftp 192.0.2.7 put copy upload",
 "rsync --whole-file 192.0.2.7::pub/note rsfile",
 "cat rsfile",
 "ftpcli 192.0.2.7",
 "wget -O ww http://192.0.2.7/note",
 "cat ww",
 "smbprobe 192.0.2.7 public",
 "smb ls 192.0.2.7 public",
 "smb cat 192.0.2.7 public note",
 "smb get 192.0.2.7 public note sf",
 "cat sf",
 "nfs 192.0.2.7 892 /export",
 "ls /net",
 "cat /net/note",
 "nfs get /net/note nf",
 "cat nf",
 "nfs umount",
 "wget ftp://192.0.2.7/note",
 "cat note",
 "mkdir mirror",
 "rsync --verify-disk -rtp 192.0.2.7::pub/ mirror",
 "cat mirror/note",
 "rsync -rtp 192.0.2.7::pub/ mirror",
 "netstat -an",
 "route",
 "arp -a",
 "traceroute -m 4 192.0.2.7"
}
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
 if bottom:find("Name %(anonymous%)") and not sentname then post("\r");sentname=true;return end
 if bottom:find("ftp>") and not sentbye then post("pwd\rls\rbinary\rbye\r");sentbye=true;return end
 if login==2 and jobs[index] and jobs[index]:match("^ping") and bottom:find("icmp_seq=") and bottom~=before then
  report("REPLY",index,sec,bottom);before=bottom
 end
 if login==2 and sec>last+40 and not stuck then report("STUCK",table.concat(lines,"|"));stuck=true end
 if login==2 and bottom:match("[#$] _$") then
 report("END",index,sec,table.concat(lines,"|"))
 index=index+1
 if not jobs[index] then report("COMPLETE",sec);diagKey:remove();diagAck:remove();diagAckW:remove();bsd65_stop_irq=true;return end
 last=sec;report("JOB",index,sec,jobs[index])
 post(jobs[index].."\r")
 end
end)
