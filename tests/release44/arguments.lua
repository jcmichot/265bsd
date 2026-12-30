
local m=manager.machine
local s=m.devices[':maincpu'].spaces.program
local queue=""
local function post(line) queue=queue..line end
diagKey=s:install_read_tap(0xc000,0xc000,"testkeyboard",function(a,v) if #queue>0 then return queue:byte(1)+128 end end)
local function ack(a,v) if #queue>0 then queue=queue:sub(2) end end
diagAck=s:install_read_tap(0xc010,0xc010,"testack",ack)
diagAckW=s:install_write_tap(0xc010,0xc010,"testackw",ack)
local jobs={"","cat /etc/motd > /baseline","echo /samples/note0* /samples/note1* > /multi","echo /bin/* > /list","wc /list","ls -1 /bin/* > /names","wc /names","cat /samples/* > /both","cat /etc/motd >> /both","wc /samples/* > /counts","sum /samples/* > /sums","echo \"/bin/*\"","echo hello | wc","c89 --ansi -o t t.c","./t","echo done","echo /bin/* | wc","time echo /bin/*","time echo /bin/* > /timed","time ls -1 /bin/* > /ls2","time echo hello","time echo /bin/* | wc","chmod 644 /samples/*","touch /samples/*","time wc /samples/* > /counts2","nice -n 10 echo /bin/* > /niceout","mkdir /aaa /bbb","rmdir /aaa /bbb","rm /samples/note0*","ls -1 /samples > /kept","make t","cp /samples/note10 /aa", "ln /aa /bb", "mv /bb /cc", "head -1 /cc > /hh", "cat /cc | tee /dd", "write /out /bin/*", "append /out /samples/*", "df -h > /diskuse", "cat /samples > /invalid", "cp /aa /samples", "echo /samples/note1* > /after", "echo /samples/note10/*", "echo /unknown/*", "ls -1 /samples/note1* > /ls3", "time echo /bin/* > /last", "wc /last"}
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
 if login==2 and bottom:match("# _$") then
 report("END",index,sec,table.concat(lines,"|"))
 index=index+1
 if not jobs[index] then
  report("COMPLETE",sec)
  diagKey:remove()
  diagAck:remove()
  diagAckW:remove()
  -- Let the TransWarp interrupt coroutine finish before closing MAME.
  bsd65_stop_irq=true
  return
 end
 last=sec;report("JOB",index,sec,jobs[index])
 post(jobs[index].."\r")
 end
end)
