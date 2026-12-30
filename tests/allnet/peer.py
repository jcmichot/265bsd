"""Private Ethernet test peer. No host routing or external network access."""
import os,sys,subprocess,socket,struct,time
pack=struct.pack
ip=socket.inet_aton
def checksum(body):
 if len(body)%2:body+=b'\0'
 x=sum(struct.unpack('!%dH'%(len(body)//2),body))
 while x>65535:x=(x&65535)+(x>>16)
 return 65535-x
def udp(src,dst,data):
 return pack('!4H',src,dst,len(data)+8,0)+data
server=ip('10.23.0.1')
client=ip('10.23.1.87')
dns=ip('192.0.2.53')
mac=bytes.fromhex('020000000001')
def smb(msg,st):
 assert msg[4:8]==b'\xfeSMB'
 p=bytearray(msg[4:68])
 cmd=p[12]
 print('SMB',cmd,flush=True)
 p[16]=1;p[14]=1;p[40]=9
 if cmd>=3:p[36]=4
 size={0:65,1:9,3:16,5:89,6:60,8:17,14:9}[cmd]
 body=bytearray(size&254);body[0]=size
 if cmd==0:body[4:6]=pack('<H',0x210)
 if cmd==1:
  if msg[100]==1:p[8:12]=pack('<I',0xc0000016)
  body[2]=1
 if cmd==3:body[2]=1
 if cmd==5:body[48]=9;body[64]=1
 if cmd==8:body[2]=80;body[4]=9;body+=b'NET-PASS\n'
 if cmd==14:
  if st[2]:p[8:12]=pack('<I',0x80000006)
  else:
   st[2]=b'listed';body[2]=72;body[4]=72
   row=bytearray(64);row[40]=9;row[60]=8
   body+=row+'note'.encode('utf-16le')
 return pack('!I',len(p)+len(body))+p+body
def nfs(q):
 proc=q[23]
 print("NFS",proc,flush=True)
 def words(*n):return pack('!%dI'%len(n),*n)
 header=q[:4]+words(1,0,0,0,0,0)
 if proc==1:return header+words(4,1,1,1)
 if proc==3:return header+words(4,2,0,0)
 if proc==6:return header+words(0,9,1,9)+b'NET-PASS\n'+bytes(3)
 if proc==16:return header+words(0,0,0,1,0,2,4)+b'note'+words(0,1,0,1)
 raise ValueError(proc)

def tcpframe(port,seq,ack,flags,data=b''):
 body=pack('!HHIIBBHHH',43210,port,seq,ack,80,flags,4096,0,0)+data
 c=checksum(server+client+pack('!BBH',0,6,len(body))+body)
 body=body[:16]+pack('!H',c)+body[18:]
 hdr=pack('!BBHHHBBH',69,0,20+len(body),1,0,64,6,0)+server+client
 return (bytes.fromhex('026502000065')+mac+b'\x08\0'+hdr[:10]+pack('!H',checksum(hdr))+hdr[12:]+body).ljust(60,b'\0')
def tcpresp(p):
 global conn
 port,_,seq,ack=struct.unpack('!HHII',p[34:46])
 flags=p[47]
 data=p[34+(p[46]>>4)*4:14+int.from_bytes(p[16:18],'big')]
 print('TCP',port,flags,data,flush=True)
 if flags==18:
  conn=True
  return tcpframe(port,101,seq+1,16)
 if flags&1:
  conn=False
  return
 if data:
  send=b''
  if data.startswith(b'> '):send=b'quit\r\n'
  commands={b'220':b'USER anonymous',b'331':b'PASS test',b'230':b'PWD',b'257':b'QUIT'}
  if data[:3] in commands:send=commands[data[:3]]+b'\r\n'
  return tcpframe(port,ack,seq+len(data),16,send)
conn=False

# Use a non-sector-aligned file to exercise short final reads.
bulk = os.getenv("SUITE") == "bulk"
sample = b"0123456789abcdef"*64+b"!" if bulk else b"NET-PASS\n"
# Checksum of the four-byte zero seed followed by the exact fixture.
digest = bytes.fromhex("52d519d64ff073644b1a9095b2197082" if bulk else "66887c21e09e6c3437e5d683428d2da4")
# Distinct files detect stale data or arguments reused across transfers.
files={b'alpha':b'NET-PASS\n', b'beta':b'SECOND-OK\n', b'part':b'NET-'}
files.update({b'ft1':files[b'alpha'], b'ft2':files[b'beta'], b'ft*':b'ft1\r\nft2\r\n'})
active_port = offset = 0
upload = sample
pending={}
sessions={}
cache={}
# The data FIN and the control reply use different TCP connections.
# Retain the exact 226 segment until its own cumulative ACK arrives.
# Never retransmit ICMP or count a TCP retry as another file transfer.
completions = {}
def service_completions():
 now = time.monotonic()
 for port, (end, packet, due, retries) in list(completions.items()):
  if now < due or retries >= 4:
   continue
  a.send(packet)
  print("TCP RETRY 226", port, retries+1, flush=True)
  completions[port] = end, packet, now + 0.3*(2**retries), retries+1

def tcp(src,dst,p):
 global data,control,active_port,offset,upload
 sport,port,seq,ack,off,flags=struct.unpack('!HHIIBB',p[:14])
 msg=p[(off>>4)*4:]
 print('TCP',sport,port,flags,msg[:80],flush=True)
 assert not checksum(src+dst+pack('!BBH',0,6,len(p))+p)
 if sport in completions and ((flags&16 and ack>=completions[sport][0]) or flags&6):
  del completions[sport]
 if flags&2 and not flags&16:
  cache.pop(sport,None)
  st=sessions[sport]=[1000,port,b'',0]
  if port==21:control=sport
  if port==5000:data=sport
 else:st=sessions[sport]
 def frame(i,fl,body=b''):
  x=sessions[i]
  head=pack('!HHIIBBHHH',x[1],i,x[0],x[3],80,fl,2048,0,0)+body
  x[0]+=len(body)+int(bool(fl&3))
  ch=checksum(src+dst+pack('!BBH',0,6,len(head))+head)
  iphdr=pack('!BBHHHBBH',69,0,20+len(head),1,0,64,6,0)+src+dst
  wire=(eth+iphdr[:10]+pack('!H',checksum(iphdr))+iphdr[12:]+head[:16]+pack('!H',ch)+head[18:]).ljust(60,b'\0')
  if msg and body and i==sport:cache[i]=(seq,wire)
  if body.startswith(b'226 ') and os.getenv('SUITE')=='ftp':
   completions[i] = x[0], wire, time.monotonic()+0.3, 0
   if os.environ.pop('DROP_ONE_226', '')=='1':
    print('TEST DROP 226',i,flush=True)
    return
  a.send(wire)
 if msg and sport in cache and cache[sport][0]==seq:
  a.send(cache[sport][1]);return
 st[3]=(seq+len(msg)+int(bool(flags&3)))&0xffffffff
 if flags&18==18:
  assert sport==data and ack==st[0]
  frame(sport,16)
  if pending.get(data):frame(data,25,pending.pop(data))
  return
 if flags&2:return frame(sport,18)
 if flags&1:
  frame(sport,16)
  if port==5000:frame(control,24,b'226 OK\r\n')
  return
 if not msg:
  if pending.get(sport) and ack==st[0]:
   block=pending[sport][:512]
   pending[sport]=pending[sport][512:]
   return frame(sport,25 if not pending[sport] and port==5000 else 24,block)
  if port==8126 and st[0]==1001:return frame(sport,25,b"TELNET-OK\r\n")
  if port==21 and st[0]==1001:frame(sport,24,b'220 ready\r\n')
  return
 reply=b''
 if port==7007:return frame(sport,25,b'TCP-OK\n')
 if port==445:reply=smb(msg,st)
 if port==873:
  st[2]+=msg
  if msg.startswith(b'@RSYNC'):reply=b'@RSYNCD: 29.0\n'
  elif st[2].endswith(b'pub\n'):reply=b'@RSYNCD: OK\n'
  elif st[2].endswith(b'\n\n'):reply=bytes(4)
  elif msg==bytes(4):
   body=b'\x01\x04note'+pack('<III',len(sample),1234567,0o100644)+bytes(5)+b'\xff'*12+bytes(20)
   if b'-W\n' in st[2]:body=body[:-32]
   reply=pack('<I',len(body)+(7<<24))+body
  elif len(msg)==22:
   body=msg+pack('<I',len(sample))+sample+bytes(4)+digest+b'\xff'*12+bytes(20)
   reply=pack('<I',len(body)+(7<<24))+body
 if port==21:
  cmd=msg.split()[0]
  reply={b'USER':b'331 password',b'PASS':b'230 ok',b'EPSV':b'229 (|||5000|)',b'RETR':b'150 open',b'STOR':b'150 open',b'NLST':b'150 open',b'LIST':b'150 open',b'QUIT':b'221 bye'}.get(cmd,b'200 ok')+b'\r\n'
  if cmd==b'REST':
   offset=int(msg.split()[1])
   assert offset==4
   return frame(sport,24,b'350 restart accepted\r\n')
  if cmd==b'PORT':
   parts=bytes(map(int,msg.split()[1].split(b',')))
   assert parts[:4]==dst and len(parts)==6
   active_port=int.from_bytes(parts[4:],"big")
   assert active_port>=1024
  if cmd in (b'RETR',b'LIST',b'STOR',b'NLST'):
   name=msg.split()[1] if len(msg.split())>1 else b''
   body=files.get(name,sample)[offset:]
   offset=0
   if cmd==b'STOR':
    upload=files.get(name,files[b'beta'] if name==b'back' else sample)
    body=b''
   frame(sport,24,reply)
   if active_port:
    data=active_port
    active_port=0
    sessions[data]=[7000,5000,b'',0]
    cache.pop(data,None)
    pending[data]=body
    return frame(data,2)
   if not body:return
   pending[data]=body[512:]
   return frame(data,24 if pending[data] else 25,body[:512])
 if port==80:
  frame(sport,16);return frame(sport,25,b'HTTP/1.0 200 OK\r\nContent-Length: 9\r\n\r\nNET-PASS\n')
 if port==5000:
  st[2]+=msg
  if len(st[2])>=len(upload):
   assert st[2]==upload
   print("UPLOAD VERIFIED",len(upload),flush=True)
 if len(reply)>512:
  pending[sport]=reply[512:];reply=reply[:512]
 frame(sport,24 if reply else 16,reply)
def reply(p):
 h=p[6:12]+mac
 if p[12:14]==b'\x08\x06':
  print('ARP',socket.inet_ntoa(p[38:42]),flush=True)
  if p[20:22]!=b'\0\1' or p[38:42] not in (server,ip('10.23.0.33')):return
  return h+b'\x08\x06'+p[14:20]+b'\0\2'+mac+p[38:42]+p[22:32]
 if p[12:14]!=b'\x08\0':return
 assert checksum(p[14:34])==0
 src,dst=p[30:34],p[26:30]
 proto=p[23]
 end=int.from_bytes(p[16:18],'big')+14
 payload=p[34:end]
 if proto==6:
  global eth
  if int.from_bytes(payload[:2],"big") in (8123,8124,8125):return tcpresp(p)
  eth=h+b"\x08\0";return tcp(src,dst,payload)
 if proto==17:
  sport,dport,n,c=struct.unpack('!4H',payload[:8])
  if c: assert checksum(src+dst+pack('!BBH',0,17,n)+payload)==0
  b=payload[8:]
  if dport==67:
   kind=b[242]
   print('DHCP',kind,flush=True)
   if kind not in (1,3):return
   if kind==3 and b[12:16]==client:
    print("RENEW",socket.inet_ntoa(src),flush=True);assert b[243]==55
   elif kind==3:assert b[245:249]==client and b[251:255]==server
   q=bytearray(b[:240]);q[0]=2;q[16:20]=client
   q+=bytes([53,1,2 if kind==1 else 5,54,4])+server+bytes([1,4,255,255,254,0,3,4])+server+bytes([6,4])+dns+bytes([51,4,0,0,0,24,58,4,0,0,0,8,59,4,0,0,0,18,255])
   # A long interactive FTP session can outlive the renewal stress lease.
   if os.getenv("SUITE") in ("ftp","flood"):
    q[-19:]=bytes([51,4,0,0,14,16,58,4,0,0,7,8,59,4,0,0,12,78,255])
   payload=udp(67,68,q.ljust(300,b'\0'));src=server;dst=client if b[12:16]==client else ip("255.255.255.255")
  elif dport in (2049,892,20048):payload=udp(dport,sport,nfs(b))
  elif dport==53:
   print('DNS',socket.inet_ntoa(src),b[12:-4],flush=True)
   assert src==dns
   payload=udp(53,sport,b[:2]+bytes.fromhex('81800001000100000000')+b[12:]+bytes.fromhex('c00c000100010000003c0004')+ip('192.0.2.7'))
  else:payload=udp(dport,sport,b)
 elif proto==1:
  print('ICMP',socket.inet_ntoa(src),flush=True)
  assert checksum(payload)==0
  if src==ip("192.0.2.9") and payload[7]==1:return
  if p[22]==1:
   src=server;payload=bytes([11])+bytes(7)+p[14:42]
  else:payload=b'\0'*4+payload[4:]
  payload=payload[:2]+pack('!H',checksum(payload))+payload[4:]
 else:return
 hdr=pack('!BBHHHBBH',69,0,20+len(payload),1,0,64,proto,0)+src+dst
 return h+b'\x08\0'+hdr[:10]+pack('!H',checksum(hdr))+hdr[12:]+payload
a,b=socket.socketpair(type=socket.SOCK_DGRAM)
a.settimeout(.1)
child=subprocess.Popen(sys.argv[1:],pass_fds=[b.fileno()],env=dict(os.environ,TEST_FD=str(b.fileno())))
while child.poll() is None:
 service_completions()
 try:p=a.recv(4096)
 except TimeoutError:
  if os.getenv("ACCEPT_TEST")!="1":continue
  job=[l for l in open("trace",errors="ignore") if l.startswith("JOB")]
  if not conn and 1<=len(job)<=3:a.send(tcpframe(8122+len(job),100,0,2))
  continue
 print("FRAME",len(p),p[:20].hex(),flush=True)
 r=reply(p)
 if r:a.send(r.ljust(60,b'\0'))
sys.exit(child.returncode)
