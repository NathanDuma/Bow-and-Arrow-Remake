import re,math,struct,zlib,sys
from collections import Counter
t=open(sys.argv[1]).read(); out=sys.argv[2]
V=[tuple(int(x,0) for x in m.split(',')) for m in re.findall(r'\{ ([-\d, x a-f]+) \}',t)]
buf=[None]*32; T=[]
for m in re.finditer(r'gsSPVertex\(&logoVertices\[(\d+)\], (\d+), (\d+)\)|gsSP1Triangle\((\d+), (\d+), (\d+)',t):
    g=m.groups()
    if g[0]:
        a,n,d=map(int,g[:3])
        for i in range(n): buf[d+i]=a+i
    else: T.append(tuple(buf[int(x)] for x in g[3:]))
print('verts',len(V),'tris',len(T),'bad',[x for x in T if None in x],'dups',[k for k,c in Counter(tuple(sorted(x)) for x in T).items() if c>1])
E=Counter()
for a,b,c in T:
    for e in((a,b),(b,c),(c,a)): E[tuple(V[i][:3] for i in e)]+=1
und=[e for e in E if (e[1],e[0]) not in E]; print('directed edges without opposite',len(und),'repeated',sum(c>1 for c in E.values())); print(und[:20])
flip=0
for a,b,c in T:
    A,B,C=(V[i] for i in(a,b,c)); u=[B[k]-A[k] for k in range(3)]; v=[C[k]-A[k] for k in range(3)]
    n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]
    av=[A[6+k]+B[6+k]+C[6+k] for k in range(3)]
    if sum(x*y for x,y in zip(n,av))<0: flip+=1
print('triangles whose normals disagree with winding',flip)
W=H=300; N=4; img=[[(96,96,96)]*(W*N) for _ in range(H)]
def draw(ox,yaw,mode):
    z=[[1e9]*W for _ in range(H)]
    cy,sy=math.cos(yaw),math.sin(yaw); p=math.radians(20); cp,sp=math.cos(p),math.sin(p); P=[]
    for v in V:
        x,y,zz=v[0],v[1]-28,v[2]; x,zz=x*cy+zz*sy,-x*sy+zz*cy; y,zz=y*cp-zz*sp,y*sp+zz*cp
        P.append((150+x*3,150-y*3,-zz))
    for tr in T:
        a,b,c=(P[i] for i in tr); ar=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
        if ar>=0: continue
        for y in range(max(0,int(min(a[1],b[1],c[1]))),min(H,int(max(a[1],b[1],c[1]))+2)):
            for x in range(max(0,int(min(a[0],b[0],c[0]))),min(W,int(max(a[0],b[0],c[0]))+2)):
                w0=((b[0]-x)*(c[1]-y)-(b[1]-y)*(c[0]-x))/ar; w1=((c[0]-x)*(a[1]-y)-(c[1]-y)*(a[0]-x))/ar; w2=1-w0-w1
                if min(w0,w1,w2)<-1e-6: continue
                d=w0*a[2]+w1*b[2]+w2*c[2]
                if d<z[y][x]:
                    z[y][x]=d
                    img[y][ox+x]=tuple((V[tr[0]][6+k])&255 for k in range(3)) if mode==0 else tuple(int(w0*(V[tr[0]][6+k]&255)+w1*(V[tr[1]][6+k]&255)+w2*(V[tr[2]][6+k]&255)) for k in range(3))
draw(0,.6,0);draw(300,.6,1);draw(600,2.2,1);draw(900,3.9,1)
raw=b''.join(b'\0'+bytes(v for px in r for v in px) for r in img)
ch=lambda t,d:struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open(out,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W*N,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
