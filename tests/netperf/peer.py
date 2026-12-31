import os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
# Exercise the first byte after the 64 KiB continuation boundary.
FILE_SIZE = 65537 if os.getenv("EDGE") == "1" else 262144
failures=[0]
from pathlib import Path
src=Path('../../tests/allnet/peer.py').read_text()
exec(src[:src.index(' if cmd==5:')]+'''
 if cmd==5:
  body[24:32]=pack('<Q',(11644473600+1704067200)*10000000)
  body[48:52]=pack('<I',FILE_SIZE);body[64]=1
  name=msg[120:].decode("utf-16le",errors="ignore").strip(chr(0))
  print("OPEN",repr(name),flush=True)
  if not name or name.endswith("ftp.apple.asimov.net"):body[56]=16
  elif not name.endswith("FLASHTEL.PNG"):p[8:12]=pack("<I",0xc0000034)
 if cmd==14:
  if st[2]:p[8:12]=pack('<I',0x80000006)
  else:
   st[2]=1;body[2]=72
   rows=b''
   for name in ['FLASHTEL.PNG','ftp.apple.asimov.net']:
    row=bytearray(64)
    row[24:32]=pack('<Q',(11644473600+1704067200)*10000000)
    row[40:44]=pack('<I',FILE_SIZE);row[60]=len(name)*2
    if name[0]=='F':row[0]=88
    else:row[56]=16
    rows+=row+name.encode('utf-16le')
   body[4:8]=pack('<I',len(rows));body+=rows
 if cmd==8:
  want,off=struct.unpack_from('<IQ',msg,72)
  print('READ',off,want,flush=True)
  if os.getenv("FAULT") and off<=206848<off+want and failures[0]<2:
   failures[0]+=1;print("INJECT",off,flush=True);p[8:12]=pack("<I",0xc00000b5);return pack("!I",80)+p+body
  st[0]+=want
  if st[0]>FILE_SIZE:raise ValueError("window overflow")
  body[2]=88;body[4:8]=pack('<I',want)
  body+=bytes(8)+(b'A' if off<65536 else b'B')*want
  p[16]=3;p[32:40]=pack('<Q',123)
  pending=bytearray(p);pending[8:12]=pack('<I',259)
  p[14]=0
  return pack('!I',72)+pending+bytes(8)+pack('!I',len(p)+len(body))+p+body
 return pack('!I',len(p)+len(body))+p+body
''')
def nfs(q):
 def words(*n):return pack('!%dI'%len(n),*n)
 header=q[:4]+words(1,0,0,0,0,0)
 name=b'ftp.apple.asimov.net'
 print('RPC',q[23],flush=True)
 if q[23]==6:
  pos,n=struct.unpack('!QI',q[-12:])
  print('READ',pos,n,flush=True)
  return header+words(0,n,int(pos+n==FILE_SIZE),n)+(b'A' if pos<65536 else b'B')*n+bytes((-n)%4)
 if q[23]==1:return header+words(4,1,1,1)
 if q[23]==3:
  if name not in q and b"FLASHTEL" not in q:return header[:-4]+words(2)
  attr=bytearray(84);attr[3]=2 if name in q else 1
  attr[24:28]=words(FILE_SIZE);attr[68:72]=words(1704067200)
  return header+words(4,2,1)+attr+words(0)
 if q[23]==16:return header+words(0,0,0,1,0,2,len(name))+name+words(0,1,0,1)
 return header

if os.getenv("CARD") != "wiz":
 server=ip("192.168.65.1")
 client=ip("192.168.65.2")
 rest=src[src.index("def tcpframe"):]
 rest=rest.replace("if port==445:reply=smb(msg,st)", "if port==445:reply=smb(msg,[0,0,0]);pending[sport]=reply[512:];reply=reply[:512]")
 rest=rest.replace("subprocess.Popen(sys.argv[1:],","subprocess.Popen(sys.argv[1:],cwd=os.environ['LAB_DIR'],")
 exec(rest)

b=Path('../../tools/mame/netlab/bridge.py').read_text()
exec(b[:b.index('            if dest !=')]+'''            self.st=[0,0,0];self.rx=b''
            r[3]=23
'''+b[b.index('        elif cmd == 32'):b.index('            if r[0] == 2:',b.index('        elif cmd == 32'))]+'''            if r[0]==2:
                packet=nfs(payload)
                self.rx=address+struct.pack("!HH",port,len(packet))+packet
            else:self.rx=smb(payload,self.st)
            put(r,34,end);r[2]|=16
        elif cmd==64:put(r,38,(word(r,42)-word(r,40))&65535)
        elif cmd==0 and not word(r,38):
            data=getattr(self,'rx',b'')[:2048];self.rx=getattr(self,'rx',b'')[2048:]
            put(r,38,len(data));put(r,42,word(r,40)+len(data))
'''+b[b.index('        return data\n'):])
