import mfa,sys
mfa.load(sys.argv[1])
from mfa import *
out=Path('build/events');out.mkdir(parents=True,exist_ok=True)
for f in range(27):
 (out/f'{f}.txt').write_text(listing(f),'utf8')
 os=objdef(f)
 (out/f'{f}.obj').write_text('\n'.join(f'{oid} {os[oid][2]} {x},{y},{l} T{os[oid][1]} @{h}' for x,y,l,h,_,_,oid,_ in inst(f)),'utf8')
for fr in (3,1):
 for oid,(at,ty,name,off) in objdef(fr).items():
  if ty==2 and (i(off+4)!=0 or i(off+16)!=32 or oid in (81,80,113,97,51,160)):
   x,moves=mov(off)
   print(oid,name,i(off+4),i(off+8),i(off+12),i(off+16),b[off+28:off+50].hex(),b[x:x+8].hex(), 'mov2',[(ty,len(b)) for _,ty,b in moves] if len(moves)>1 else '')
print('missing',imginfo().keys()-{int(f.stem) for f in (Path(sys.argv[1])/'Images').glob('*.png')})
