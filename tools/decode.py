from pathlib import Path
import struct
import mfa as m
from mfa import i, u, s, st, mov, objdef, inst, imginfo, groups, readarg, parts

def direction_table(x):
    rows = []
    n = i(x)
    assert 0 < n <= 256, (x,n)
    x += 4
    for a in range(n):
        name,x = st(x)
        count = i(x)
        assert 0<=count<=32,(x,a,count)
        x+=4
        for _ in range(count):
            d,smin,smax,repeats,back,length = struct.unpack_from('<6i', m.b,x)
            assert 0<=d<32 and 0<=length<=500,(x,d,length)
            x+=24
            ids=struct.unpack_from('<%di'%length,m.b,x)
            if ids: rows.append((a,d,smin,smax,repeats,back,ids))
            x+=4*length
    return rows,x

def parse_obj(oid,raw):
    at,ty,name,off=raw
    fx=i(off+4)
    d=dict(id=oid,ty=ty,name=name,fx=fx,alpha=2*i(off+8) if fx==1 else 0,
           global_obj=bool(i(off+16)&4), flags=0,visible=True,ink=0,fade=0,
           animations=[],moves=[],initial=0,low=0,high=0,images=[],text='',width=0,height=0,
           font=0,align=0,style=0,obstacle=0)
    if ty==1:
        d.update(images=[i(off+50)],obstacle=i(off+42))
    elif ty in (2,3,7):
        x,moves=mov(off)
        base=off+42-(13 if fx==1 else 0)+(9 if ty==7 else 0)
        d.update(flags=i(base),visible=bool(i(base+4)&8),ink=i(base+4),moves=moves)
        if ty==2:
            if m.b[x+5]==1:
                d['fade']=i(x+52)
                x+=62
            assert m.b[x+6]==1,(oid,name,x,m.b[x:x+75].hex())
            d['animations'],end=direction_table(x+7)
        if ty==7:
            val,lo,hi,style,_,_,_,_,_,w,h,n=struct.unpack_from('<12i',m.b,x+6)
            assert 0<=n<=100,(oid,name,n)
            d.update(initial=val,low=lo,high=hi,style=style,width=w,height=h,images=list(struct.unpack_from('<%di'%n,m.b,x+54)))
        if ty==3:
            d.update(width=i(x+6),height=i(x+10),font=i(x+14),align=i(x+22),text=st(x+34)[0])
    return d

def scene(fr):
    a=m.frames[fr]
    name,z=st(a+4)
    os={oid:parse_obj(oid,r) for oid,r in objdef(fr).items()}
    assert set(os)=={v[6] for v in inst(fr)}
    header=m.b[a:min(obj[0] for obj in objdef(fr).values())]
    fades=[0,0]
    for match in m.re.finditer(b'STDTFADE',header):
        pos=match.end()
        duration,k=struct.unpack_from('<ii',header,pos)
        fades[k]=duration
    return dict(handle=i(a),num=fr,name=name,w=i(z),h=i(z+4),objects=os,instances=inst(fr),
                events=list(groups(fr)),fadein=fades[0],fadeout=fades[1])

if __name__=='__main__':
    import sys
    from collections import Counter
    m.load(sys.argv[1])
    images=imginfo()
    scenes=[scene(f) for f in range(27)]
    print('frames',len(scenes),'objects',sum(len(f['objects']) for f in scenes))
    anim=[r for f in scenes for d in f['objects'].values() for r in d['animations']]
    print('anim',len(anim),'reps',Counter(r[4] for r in anim),'dir',Counter(r[1] for r in anim))
    print('counter styles',Counter(d['style'] for f in scenes for d in f['objects'].values() if d['ty']==7))
    print('special',[(d['name'],d['visible'],d['style'],d['images'][:3]) for f in scenes for d in f['objects'].values() if d['ty']==7 and d['style'] not in (1,4)])
    print('flags',Counter((d['ty'],d['flags'],d['ink']) for f in scenes for d in f['objects'].values()))
    print('other',set(v for r in anim for v in r[-1])-set(images))
    for f in scenes:
        for oid,d in f['objects'].items():
            if f['num'] in (3,13,19) and oid in (49,50,80,81,94,97,104,108,109,138,111,135,137,156,165,167,174,179,192,195,302,301,304,307,320,322,343):
                print(oid,d['name'],d['visible'],d['alpha'],[(r[0],r[1],r[3:6],len(r[-1]),images[r[-1][0]][:4]) for r in d['animations'][:2]])
