-- Isolated register model, not a throughput benchmark.
local regs,addr,mode={[26]=85,[27]=85},0,0
local base=0xc0d4
local function get16(p) return (regs[p] or 0)*256+(regs[p+1] or 0) end
local function put16(p,v) regs[p]=v>>8;regs[p+1]=v&255 end
local function fill(p,data)
 for i,b in ipairs(data) do regs[p+i-1]=b end
end
local received=0
-- Test-only responses for W5100 socket zero. Frame offsets start at zero.
local function setword(b,p,x) b[p]=(x>>8)&255;b[p+1]=x&255 end
local function sum(b,p,n)
 local v=0
 for i=p,p+n-1,2 do v=v+(b[i]<<8)+(i+1<p+n and b[i+1] or 0) end
 while v>65535 do v=(v&65535)+(v>>16) end
 return (~v)&65535
end
local function rawsend()
 local sendend=get16(0x424)
 local n=(sendend-(regs.last or 0))&65535
 local b={}
 for i=0,n-1 do b[i]=regs[0x4000+(((regs.last or 0)+i)&2047)] end
 regs.last=sendend
 local function put(p,bytes) for i,x in ipairs(bytes) do b[p+i-1]=x end end
 local function copy(o,i,n)
  local t={}
  for k=0,n-1 do t[k]=b[i+k] end
  for k=0,n-1 do b[o+k]=t[k] end
 end
 local mac={2,0,0,0,0,1}
 copy(0,6,6);put(6,mac)
 if b[13]==6 then
  print("ARP",b[38],b[39],b[40],b[41])
  setword(b,20,2);copy(32,22,10);put(22,mac)
  for i=0,3 do b[28+i]=regs[0x4000+((sendend-n+38+i)&2047)] end
 else
  assert(sum(b,14,20)==0)
  local dest={b[30],b[31],b[32],b[33]}
  local ttl=b[22]
  if b[23]==1 then
   assert(sum(b,34,64)==0)
   if dest[4]==9 and b[41]==1 then return end
   if ttl==1 then
    copy(42,14,28);put(34,{11,0,0,0,0,0,0,0});dest={10,23,1,1};n=70
   else b[34]=0;n=98 end
   setword(b,36,0);setword(b,36,sum(b,34,n-34))
  elseif b[23]==17 and b[37]==53 then
   copy(36,34,2);setword(b,34,53);setword(b,40,0)
   setword(b,44,0x8180);setword(b,48,1)
   n=34+b[38]*256+b[39]
   put(n,{192,12,0,1,0,1,0,0,0,60,0,4,192,0,2,7})
   n=n+16;setword(b,38,n-34)
  else return end
  copy(30,26,4);put(26,dest);b[22]=58
  setword(b,16,n-14);setword(b,24,0);setword(b,24,sum(b,14,20))
 end
 local function rx(i,v) regs[0x6000+((received+i)&2047)]=v end
 rx(0,(n+2)>>8);rx(1,(n+2)&255)
 for i=0,n-1 do rx(i+2,b[i]) end
 received=received+n+2;put16(0x426,n+2)
end
local rxpos,txpos,history={},{},{}
local function queueRX(b,str)
 local start=0x6000+(b-0x400)*8
 for i=1,#str do
  regs[start+(rxpos[b]&2047)]=str:byte(i)
  rxpos[b]=rxpos[b]+1
 end
 put16(b+38,rxpos[b]-get16(b+40))
end
local function pad(n) return string.rep("\0",n) end
local function smb(msg)
 local cmd=msg:byte(17)
 local size=({[0]=65,[1]=9,[3]=16,[5]=89,[6]=60,[8]=17,[14]=9})[cmd]
 print("SMB",cmd)
 local hdr={msg:byte(5,68)}
 hdr[17]=1;hdr[15]=1;hdr[41]=9
 if cmd>=3 then hdr[37]=4 end
 local body={};for i=1,size&254 do body[i]=0 end
 body[1]=size
 if cmd==0 then body[5]=16;body[6]=2 end
 if cmd==1 then
  if msg:byte(101)==1 then hdr[9]=22;hdr[12]=192 end
  body[3]=1
 end
 if cmd==3 then body[3]=1 end
 if cmd==5 then body[49]=9;body[65]=1 end
 local suffix=""
 if cmd==8 then body[3]=80;body[5]=9;suffix="NET-PASS\n" end
 if cmd==14 then
  if msg:byte(72)==0 then hdr[9]=6;hdr[12]=128
  else
   body[3]=72;body[5]=72
   suffix=pad(40).."\9"..pad(19).."\8"..pad(3).."n\0o\0t\0e\0"
  end
 end
 local out=string.char(table.unpack(hdr))..string.char(table.unpack(body))..suffix
 return string.pack(">I4",#out)..out
end
local function nfs()
 local count=get16(0x424)
 local ptr=0x4000+((regs.last or 0)&2047)
 regs.last=count
 local proc=regs[ptr+23]
 print("NFS",proc)
 local function words(...)
  local s=""
  for _,x in ipairs({...}) do s=s..string.pack(">I4",x) end
  return s
 end
 local result=string.char(regs[ptr],regs[ptr+1],regs[ptr+2],regs[ptr+3])..words(1,0,0,0,0,0)
 if proc==1 then result=result..words(4,1,1,1)
 elseif proc==3 then result=result..words(4,2,0,0)
 elseif proc==6 then result=result..words(0,9,1,9).."NET-PASS\n"..pad(3)
 elseif proc==16 then result=result..words(0,0,0,1,0,2,4).."note"..words(0,1,0,1)
 end
 rxpos[0x400]=received
 queueRX(0x400,string.char(regs[1036],regs[1037],regs[1038],regs[1039])..string.pack(">I2I2",get16(0x410),#result)..result)
 received=rxpos[0x400];regs[0x402]=16
end

local bulk=os.getenv("SUITE")=="bulk"
local sample=bulk and string.rep("0123456789abcdef",64).."!" or "NET-PASS\n"
local files={alpha="NET-PASS\n",beta="SECOND-OK\n",part="NET-"}
files.ft1,files.ft2,files["ft*"]=files.alpha,files.beta,"ft1\r\nft2\r\n"
local restart,upload=0,sample
local function tcp(b,op)
 local port=get16(b+16)
 regs[b+1]=0
 if op==1 then
  txpos[b]=0;rxpos[b]=0;history[b]=""
  regs[b+3]=19;put16(b+32,2048)
  for i=34,42,2 do put16(b+i,0) end
 elseif op==2 then
  if b==0x500 then regs[b+3]=20;return end
  regs[b+3]=23;put16(b+16,43210)
  if get16(b+4)==8123 then queueRX(b,"connect\r\n") end
 elseif op==4 then
  if port==8126 then queueRX(b,"TELNET-OK\r\n");regs[b+3]=28;return end
  regs[b+3]=23
  if port==21 then queueRX(b,"220 ready\r\n") end
 elseif op==64 then queueRX(b,"")
 elseif op==8 or op==16 then
  if b==0x500 and regs[b+3]~=0 and regs[0x403]==23 then queueRX(0x400,"226 OK\r\n") end
  regs[b+3]=0
 elseif op==32 then
  local start=0x4000+(b-0x400)*8
  local msg=""
  for i=txpos[b],get16(b+36)-1 do msg=msg..string.char(regs[start+(i&2047)]) end
  txpos[b]=get16(b+36)
  regs[b+2]=16
  print("WSEND",port,string.format("%q",msg));io.stdout:flush()
  history[b]=history[b]..msg
  if port==5000 and #history[b]>=#upload then assert(history[b]==upload);print("UPLOAD VERIFIED",#upload) end
  if port==43210 then
   local r={["220"]="USER anonymous",["331"]="PASS test",["230"]="PWD",["257"]="QUIT"}
   if msg=="> " then queueRX(b,"quit\r\n") end
   if r[msg:sub(1,3)] then queueRX(b,r[msg:sub(1,3)].."\r\n") end
  elseif port==7007 then queueRX(b,"TCP-OK\r\n")
  elseif port==445 then
   if #history[b]>=4 and #history[b]>=4+string.unpack(">I4",history[b]) then
    queueRX(b,smb(history[b]));history[b]=""
   end
  elseif port==21 then
   if history[b]:sub(-2)~="\r\n" then return end
   msg=history[b];history[b]=""
   local c=msg:match("^%S+")
   local r={USER="331 password",PASS="230 ok",EPSV="229 (|||5000|)",RETR="150 open",STOR="150 open",QUIT="221 bye",NLST="150 open",LIST="150 open"}
   local name=msg:match("^%S+ (%S+)")
   if c=="REST" then restart=tonumber(name);assert(restart==4);r.REST="350 restart accepted" end
   if c=="PORT" then
    local h,l=msg:match(",(%d+),(%d+)%s*$")
    assert(get16(0x504)==tonumber(h)*256+tonumber(l) and regs[0x503]==20)
    for i=0,3 do regs[0x50c+i]=regs[0x40c+i] end
    put16(0x510,5000);regs[0x503]=23
   end
   if c=="STOR" then upload=files[name] or (name=="back" and files.beta or sample) end
   queueRX(b,(r[c] or "200 ok").."\r\n")
   if c=="RETR" or c=="LIST" or c=="NLST" then queueRX(0x500,(files[name] or sample):sub(restart+1));restart=0;regs[0x503]=28 end
  elseif port==80 and history[b]:sub(-4)=="\r\n\r\n" then
   queueRX(b,"HTTP/1.0 200 OK\r\nContent-Length: 9\r\n\r\nNET-PASS\n");regs[b+3]=28
  elseif port==873 then
   local tail=string.rep("\255",12)..string.rep("\0",20)
   local function framed(body) queueRX(b,string.pack("<I4",#body+0x7000000)..body) end
   if msg:find("@RSYNCD") then queueRX(b,"@RSYNCD: 29.0\n")
   elseif history[b]:sub(-4)=="pub\n" then queueRX(b,"@RSYNCD: OK\n")
   elseif history[b]:sub(-2)=="\n\n" then queueRX(b,string.rep("\0",4))
   elseif msg==string.rep("\0",4) then
    framed("\1\4note"..string.pack("<I4I4I4",#sample,1234567,33188)..string.rep("\0",5)..(history[b]:find("%-W") and "" or tail))
   elseif #msg==22 then
    framed(msg..string.pack("<I4",#sample)..sample..string.rep("\0",4)..(bulk and string.char(82,213,25,214,79,240,115,100,75,26,144,149,178,25,112,130) or string.char(0x66,0x88,0x7c,0x21,0xe0,0x9e,0x6c,0x34,0x37,0xe5,0xd6,0x83,0x42,0x8d,0x2d,0xa4))..tail)
   end
  end
 end
end

local function command(op)
 if op==1 then
  received=0;put16(0x424,0);put16(0x428,0);put16(0x426,0)
  regs.last=0;regs[0x403]=regs[0x400]==0x44 and 0x42 or 0x22
  put16(0x420,2048)
 elseif op==16 then regs[0x403]=0
 elseif op==64 then put16(0x426,received-get16(0x428))
 elseif op==32 and regs[0x403]==0x42 then rawsend()
 elseif op==32 and get16(0x410)==7007 then
  rxpos[0x400]=received
  queueRX(0x400,string.char(192,0,2,7)..string.pack(">I2I2",7007,7).."UDP-OK\n")
  received=rxpos[0x400];regs[0x402]=16
 elseif op==32 and get16(0x410)~=67 then nfs()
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
  if v==128 then regs={[26]=85,[27]=85};received=0 end
 elseif a==base+1 then addr=(v<<8)|(addr&255)
 elseif a==base+2 then addr=(addr&65280)|v
 else
  regs[addr]=v
  if (addr==0x401 or addr==0x501) and regs[addr-1]==1 then tcp(addr-1,v) elseif addr==0x401 then command(v) end
  if addr==18 then print("SIPR",regs[15],regs[16],regs[17],regs[18]) end
  if mode&2~=0 then addr=(addr+1)&65535 end
 end
end)
