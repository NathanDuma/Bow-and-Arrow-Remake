import struct,sys
d=open(sys.argv[1],'rb').read()
u16=lambda o:struct.unpack_from('<H',d,o)[0]; u32=lambda o:struct.unpack_from('<I',d,o)[0]
ne=u16(0x3c); print('NE at',hex(ne),'linker',d[ne+2],d[ne+3],'flags',hex(u16(ne+12)),'autods',u16(ne+14),'heap',u16(ne+16),'stack',u16(ne+18),'CS:IP',u16(ne+22),hex(u16(ne+20)))
ns=u16(ne+0x1c); nm=u16(ne+0x1e); st=ne+u16(ne+0x22); rt=ne+u16(ne+0x24); rn=ne+u16(ne+0x26); mr=ne+u16(ne+0x28); imp=ne+u16(ne+0x2a); sh=u16(ne+0x32)
def ps(o): return d[o+1:o+1+d[o]].decode('latin1')
mods=[ps(imp+u16(mr+2*i)) for i in range(nm)]; print('modules',mods)
imps={}
for i in range(ns):
    off,ln,fl,mn=struct.unpack_from('<4H',d,st+8*i); fo=off<<sh; ln2=ln or (0x10000 if off else 0)
    r=0
    if fl&0x100:
        p=fo+ln2; r=u16(p)
        for k in range(r):
            t,f,so,a,b=struct.unpack_from('<BBHHH',d,p+2+8*k)
            if f&3==1: imps.setdefault(mods[a-1],set()).add(b)
            if f&3==2: imps.setdefault(mods[a-1],set()).add(ps(imp+b))
    print(f'seg {i+1}: file {fo:#x} len {ln2:#x} min {mn:#x} flags {fl:#x}','DATA' if fl&1 else 'CODE','relocs',r)
for m,s in imps.items(): print(m,len(s),sorted(s,key=str))
for name,o in (('resident',rn),('nonresident',u32(ne+0x2c))):
    print(name,end=': ')
    while d[o]: print(ps(o),u16(o+1+d[o]),end=', '); o+=3+d[o]
    print()
o=rt; rs=u16(o); o+=2
T={0x8001:'CURSOR',0x8002:'BITMAP',0x8003:'ICON',0x8004:'MENU',0x8005:'DIALOG',0x8006:'STRING',0x8009:'ACCEL',0x800a:'RCDATA',0x800c:'GROUP_CURSOR',0x800e:'GROUP_ICON',0x8010:'VERSION'}
if u16(ne+0x24)!=u16(ne+0x26):
  while u16(o):
    t=u16(o);n=u16(o+2);o+=8
    print('TYPE',T.get(t) or (hex(t) if t&0x8000 else ps(rt+t)),n)
    for k in range(n):
        a,l,f,i=struct.unpack_from('<4H',d,o);o+=12
        a<<=rs;l<<=rs; x=''
        if t==0x8002: x='%dx%d %dbpp'%struct.unpack_from('<ii',d,a+4)+'' if 0 else str(struct.unpack_from('<iiHH',d,a+4))
        print('  ',i&0x7fff if i&0x8000 else ps(rt+i),hex(a),l,x)
