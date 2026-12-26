import struct,sys,re
d=open(sys.argv[1],'rb').read(); print(d[:16].hex())
u16=lambda o:struct.unpack_from('<H',d,o)[0]; u32=lambda o:struct.unpack_from('<I',d,o)[0]
dirs=u32(4); o=dirs+9; magic,fl,ps=struct.unpack_from('<HHH',d,o); st=d[o+6:o+22]; mz,split,root,neg,tot,nl,ne=struct.unpack_from('<HHHhHHI',d,o+22); print('pagesize',ps,'pages',tot,'levels',nl,'files',ne)
pg=o+38; F={}
for p in range(tot):
    b=pg+p*ps
    # leaf pages: unused, nentries, prev, next
    un,n,pr,nx=struct.unpack_from('<HhHH',d,b); q=b+8
    if nl>1 and p==root: continue
    for k in range(n):
        e=d.index(b'\0',q); F[d[q:e].decode('latin1')]=u32(e+1); q=e+5
for k,v in F.items(): print(repr(k),hex(v),u32(v+4))
s=F.get('|SYSTEM')+9; print('system magic',hex(u16(s)),'minor',u16(s+2),'major',u16(s+4),'date',u32(s+6),'flags',hex(u16(s+10))); 
import datetime; print(datetime.datetime.fromtimestamp(u32(s+6),datetime.UTC))
print(d[s+12:s+12+300])
if '|Phrases' in F: print('phrases')
t=F['|TOPIC']+9; n=u32(F['|TOPIC']+4); open(sys.argv[2],'wb').write(d[t:t+n])
for m in re.finditer(rb'[\x20-\x7e]{6,}',d[t:t+n]): print(m.group().decode())
