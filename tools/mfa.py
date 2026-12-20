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
def objdef(fr):
 out={}
 for r in re.finditer(rb'([\x01\x02\x03\x07\x20-\x24]\x00\x00\x00)(..\x00\x00)(.\x00\x00\x80)((?:[\x20-\x7e]\x00){1,64})\x01\x00\x00\x00',b[frames[fr]:events[fr]],re.DOTALL):
  at=r.start()+frames[fr]
  out[i(at+4)]=(at,i(at),r.group(4).decode('utf-16le'),at+12+len(r.group(4)))
 return out
def inst(fr):
 ev=events[fr];ns=[n for n in range(1,400) if i(ev-4-32*n-4)==n]
 assert len(ns)==1
 start=ev-4-32*ns[0]
 return [struct.unpack_from('<8i',b,k) for k in range(start,ev-4,32)]
def mov(off):
 x=b.find('Movement #'.encode('utf-16le'),off,off+420)-4
 if x<0:return None
 n=i(x-4); moves=[]
 for j in range(n):
  name,z=st(x)
  ext,z=st(z)
  moves.append((name,i(z),b[z+8:z+8+i(z+4)]));x=z+8+i(z+4)
 return x,moves
def imginfo():
 x=34941684
 imgs={}
 for _ in range(i(x)):
  x+=4
  h=i(x);l=i(x+12)
  imgs[h]=(u(x+16),u(x+18),s(x+24),s(x+26),s(x+28),s(x+30))
  x+=32+l
 return imgs
def parts(v):
 x=2
 while x<len(v)-4:
  ty,num,size=struct.unpack_from('<hhH',v,x);assert size>=6
  val=v[x+6:x+size]
  yield ty,num,val
  x+=size
 assert x+4==len(v)
def readarg(t,v):
 if t in (15,22,23,27,45):
  r=['=','!=','<=','<','>=','>'][v[0]] if t==23 else ''
  for ty,n,a in parts(v):
   number=int.from_bytes(a[:2],'little')
   if (ty,n)==(-1,0):r+=str(int.from_bytes(a,'little',signed=True))
   elif (ty,n)==(-1,3):r+=repr(a.decode('utf-16le').strip('\x00'))
   elif (ty,n)==(2,16):r+=str(number)+chr(65+a[4])
   else:r+={(-1,-1):'(',(-1,-2):')',(-1,1):'rand(',(-1,4):'str(',(-2,2):'vol(', (0,2):'+',(0,4):'-',(0,6):'*',(0,8):'/',(2,1):'y'+str(number),(2,11):'x'+str(number),(7,80):'$'+str(number),(33,82):'ini(',(34,85):'day',(34,86):'month'}[ty,n]
  return r
 if t==1:return '@'+str(int.from_bytes(v[2:4],'little'))
 if t==6:return v[4:].decode('utf-16le').rstrip('\0')
 if t in (9,16):return '%s(%s,%s)'%struct.unpack_from('<h2xhh',v)+(':'+str(int.from_bytes(v[24:26],'little')) if t==9 else '')
 if t==57:return 'mv'+str(v[0])
 return str(int.from_bytes(v[:4],'little'))
opnames=[{-6:{-1:'keypress',-2:'key',-4:'hover',-5:'click',-7:'clickOn',-8:'mouse'},-4:{-7:'at',-8:'every'},-3:{-1:'start'},-1:{-1:'always',-3:'cmp',-6:'once',-7:'edge'},2:{-2:'animend',-4:'over',-7:'stop?',-17:'x?',-22:'out?',-23:'obstacle',-27:'var',-29:'visible',-32:'frame',-34:'pick?'},7:{-81:'cnt'}},
 {-5:{0:'create'},-3:{0:'next',2:'goto',4:'exit',7:'center',8:'camX'},-2:{1:'stopaudio',11:'play',12:'loop',17:'volume',20:'master'},2:{1:'pos',3:'setY',6:'speed',13:'move',17:'anim',19:'anspeed',23:'dir',24:'destroy',26:'hide',27:'show',31:'set',32:'add',33:'sub',58:'front?',65:'alpha'},3:{65:'alpha',88:'string'},7:{26:'hide',27:'show',28:'blink',80:'=',81:'+=',82:'-=',84:'max',85:'color'},33:{80:'group',86:'file',87:'save'}}]
def text_event(k,z):
 ty,op,oid,f,f2,o,ps=z
 name=opnames[k][ty][op]
 head=('!' if f2&1 else '')+(str(oid)+'.' if ty>=0 else '')+name
 return head+('('+','.join(readarg(t,v) for t,v in ps)+')' if ps else '')
def listing(fr):
 return '\n'.join(f'{j}'+('*' if f else '')+' '+' '.join(text_event(0,o) for o in c)+' : '+' '.join(text_event(1,o) for o in a) for j,(f,c,a) in enumerate(groups(fr)))
