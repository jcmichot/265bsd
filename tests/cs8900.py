from csbus import *
b=1024
bus.write(1,addr(host)+addr('255.255.255.0')+bytes.fromhex(mac.replace(':',''))+bytes(4))
connect(b,67,2)
send(b,b'discover')
assert frame()[UDP].dport==67
inject(UDP(sport=67,dport=68)/b'offer')
assert bus.read(24584,5)==b'offer'
print('PASS broadcast DHCP transport')
bus.write(15,addr(client))
connect(b,53,2)
send(b,b'query')
arp()
assert frame()[UDP].dport==53
inject(UDP(sport=53,dport=50000)/b'answer')
assert bus.read(24584,6)==b'answer'
print('PASS ARP and DNS transport')
for b,port,data in [(1024,80,b'GET / HTTP/1.0\r\n\r\n'),(1024,21,b'USER anonymous\r\n'),(1280,42000,bytes(range(256))*2)]:
    connect(b,port)
    syn=frame()[TCP]
    seq=syn.seq+1
    def reply(flags,n,payload=b''):
        inject(TCP(sport=port,dport=50000,flags=flags,seq=n,ack=seq)/payload)
    reply('SA',100)
    assert frame()[TCP].ack==101
    send(b,data)
    assert bytes(frame()[TCP].payload)==data
    seq+=len(data)
    reply('A',101)
    assert bus.read(b+2,1)[0]&16
    for i in range(5):
        body=bytes([i])*511
        reply('PA',101+i*511,body)
        assert frame()[TCP].ack==101+(i+1)*511
        start=24576+8*(b-1024)
        assert all(bus.read(start+((i*511+j)%2048),1)[0]==i for j in range(511))
        bus.write(b+40,word((i+1)*511));bus.write(b+1,b'@');frame()
    reply('FA',101+5*511)
    assert bus.read(b+3,1)==bytes([28])
    frame()
    bus.write(b+1,b'\x10');frame()
    print('PASS TCP port',port,'checksum, TX, RX, wrap and FIN')
