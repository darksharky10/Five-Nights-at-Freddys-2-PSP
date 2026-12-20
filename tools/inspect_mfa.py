from pathlib import Path
import sys,struct,re,mmap
from collections import Counter,defaultdict
def u(off):return struct.unpack_from('<H',b,off)[0]
def i(off):return struct.unpack_from('<i',b,off)[0]
def s(off):return struct.unpack_from('<h',b,off)[0]
def st(x):
 n=u(x)*2;assert u(x+2)==32768,(x,u(x+2));return b[x+4:x+4+n].decode('utf-16le'),x+4+n
def load(p):
 global b,frames,events
 with next(Path(p).glob('*.mfa')).open('rb') as f:
  b=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
 frames=list(struct.unpack_from('<28i',b,222454186))
 events=[b.find(b'Evts',x,y) for x,y in zip(frames,frames[1:])]
def groups(frame):
 p=events[frame]+8;end=p+i(p-4)
 while p<end:
  n=-s(p);nc,na=b[p+2:p+4];flags=u(p+4)
  assert n>0,(p,n)
  x=p+14
  result=[[],[]]
  for k,count in enumerate((nc,na)):
   for _ in range(count):
    size,obj,op,oid,oi2,fl,fl2,num,oth=struct.unpack_from('<HhhHHBBBB',b,x)
    start=x+(14 if k else 16)
    params=[]
    for j in range(num):
     l,ty=u(start),u(start+2)
     params.append((ty,b[start+4:start+l]));start+=l
    assert start==x+size,(x,start,x+size)
    result[k].append((obj,op,oid,fl,fl2,oth,params))
    x+=size
  assert p+n==x,(frame,p,n,x)
  yield (flags,*result)
  p+=n
 assert p==end
def objects(frame):
 p=b.find(b'EvOb',events[frame],frames[frame+1])
 if p<0:return {}
 out={};n=i(p+4);x=p+8
 for _ in range(n):
  oid=i(x);obj=u(x+6)
  name,x=st(x+8);ty,x=st(x)
  out[oid]=(name,obj,u(x+2),ty)
  x+=10
 return out
if __name__=='__main__':
 load(sys.argv[1])
 stats=[Counter(),Counter()]
 pars=defaultdict(Counter)
 fs=Counter()
 for fr,x in enumerate(frames[:-1]):
  name,z=st(x+4)
  oo=objects(fr)
  gg=list(groups(fr))
  print(fr,x,i(x),name,i(z),i(z+4),'objects',len(oo),'events',len(gg))
  for g in gg:
   fs[g[0]]+=1
   for k in range(2):
    for obj,op,oid,f,f2,o,ps in g[k+1]:
     stats[k][obj,op]+=1
     for t,v in ps:pars[t][(len(v),v[:20].hex())]+=1
  if fr==3:print(' '.join(str(h)+':'+v[0] for h,v in oo.items()))
 print('flags',fs)
 for stats1 in stats:print(' '.join('%s.%s=%s'%(*k,v)for k,v in sorted(stats1.items())))
 for t,c in sorted(pars.items()):print(t,sum(c.values()),c.most_common(3))
