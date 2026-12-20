"""Translate this MFU2 project's event records to data tables, never executable input text."""
from pathlib import Path
import sys,struct,json,collections
import mfa
from decode import scene
from mfa import i, parts, readarg
GEN=Path('build')
STR=['','level','beatgame','beat6','beat7','lives','cine','term','turn','freddy2']+['c'+str(i) for i in range(1,11)]
def stringid(text):
    if text not in STR:STR.append(text)
    return STR.index(text)

def as_c(t,v):
    # All strings go into a quoted table. Expressions use numeric IDs only.
    val=int.from_bytes(v[:2],'little')
    if t==1:return int.from_bytes(v[2:4],'little')
    if t in (2,24,29):return int.from_bytes(v[:4],'little')
    if t==6:return sounds[v[4:].decode('utf-16le').rstrip('\0').casefold()]
    if t in (10,14,26,32,44,50,57):return val
    assert t in (15,22,23,27,45),t
    pieces=list(parts(v))
    out=''
    for ty,n,a in pieces:
        arg=int.from_bytes(a[:2],'little')
        if (ty,n)==(-1,0):out+=str(int.from_bytes(a,'little',signed=True))
        elif (ty,n)==(-1,3):
            text=a.decode('utf-16le').strip('\x00')
            out+=str(9 if text=='c' else stringid(text))
        elif (ty,n)==(2,16):out+='varval(%d,%d)'%(arg,a[4])
        else:out+={(-1,-1):'(',(-1,-2):')',(-1,1):'draw_random(',(-1,4):'(',(-2,2):'channel_volume(',
             (0,2):'+',(0,4):'-',(0,6):'*',(0,8):'/',(2,1):'obj_y(%d)'%arg,(2,11):'obj_x(%d)'%arg,
             (7,80):'counter(%d)'%arg,(33,82):'save_get(',(34,85):'calendar_day',(34,86):'calendar_month'}[ty,n]
    if out.lstrip('-').isdigit():return int(out)
    # This project has nonnegative integer dividends, night >= 1 in game.
    out=out.replace('/counter(123)','/maxi(1,counter(123))')
    if out not in exprs:exprs.append(out)
    return 0x70000000+exprs.index(out)

def opcode(op):
    ty,code,oid,f,f2,o,ps=op
    args=[];compare=0
    for t,v in ps:
        if t==25:continue
        if t==23:compare=v[0]
        if t in (9,16):
            ref,dx,dy=struct.unpack_from('<h2xhh',v)
            args.extend((ref,dx,dy))
            if t==9:
                args.append(int.from_bytes(v[24:26],'little'))
                oid=int.from_bytes(v[20:22],'little')
        else:args.append(as_c(t,v))
    assert len(args)<=4
    args.extend([0]*(4-len(args)))
    return (ty,code,f2&1,compare,oid,*args)

def table(file,ty,name,rows):
    file.write('static const '+ty+' '+name+'[] = {\n')
    for row in rows:
        file.write('  {'+','.join(map(str,row))+'},\n')
    file.write('};\n')

def build(source):
    global sounds,exprs
    GEN.mkdir(exist_ok=True)
    sounds=json.loads((GEN/'sounds.json').read_text('utf8'));exprs=[]
    mfa.load(source)
    frames=[scene(idx) for idx in range(27)]
    ops=[];groups=[];animations=[];pictures=[];definitions=[];instances=[];levels=[];paths=[];nodes=[]
    audit=[]
    handle_map={fr['handle']:fr['num'] for fr in frames}
    assert sorted(handle_map)==list(range(27))
    for fr in frames:
        og,oi=len(groups),len(instances)
        imap={}
        for oid,d in fr['objects'].items():
            imap[oid]=len(definitions)
            a_start,p_start,m_start=len(animations),len(pictures),len(paths)
            pictures.extend(d['images'])
            for anim,dir,lo,hi,reps,back,ids in d['animations']:
                animations.append((anim,dir,lo,hi,reps,back,len(pictures),len(ids)))
                pictures.extend(ids)
            for name,mtype,data in d['moves']:
                start=len(nodes);loop=reverse=reset=0
                if mtype==5:
                    count=struct.unpack_from('<H',data,12)[0]
                    loop,reverse,reset=data[18:21]
                    assert len(data)==22+18*count
                    for k in range(count):
                        q=22+18*k
                        speed,angle,dx,dy,cos,sin,step,wait=struct.unpack_from('<BBhhhhHH',data,q+2)
                        nodes.append((dx,dy,speed,step,wait,angle))
                paths.append((mtype,loop,reverse,reset,start,len(nodes)-start))
            # The project marks fixed sprites with OEFLAG_SCROLLINGINDEPENDANT.
            definitions.append((oid,d['ty'],int(d['global_obj']),int(d['visible']),int(bool(d['flags']&2048)),
                d['alpha'],d['fx'],d['obstacle'],d['fade'],a_start,len(animations)-a_start,p_start,len(d['images']),
                m_start,len(paths)-m_start,d['initial'],d['low'],d['high'],d['style'],d['width'],d['height'],
                stringid(d['text']),d['font'],d['align']))
        for x,y,layer,handle,flags,parent,oid,_ in fr['instances']:
            instances.append((imap[oid],x,y,layer,int(bool(flags&8))))
        for flags,conditions,actions in fr['events']:
            groups.append((len(ops),len(conditions),len(actions)))
            for op in conditions+actions:
                codes=list(opcode(op))
                if codes[0:2]==[-3,2]:codes[5]=handle_map[codes[5]]
                ops.append(codes)
        levels.append((oi,len(instances)-oi,og,len(groups)-og,fr['w'],fr['h'],fr['fadein'],fr['fadeout']))
        audit.append([fr['num'],fr['name'],fr['handle'],len(fr['objects']),len(fr['instances']),len(fr['events'])])
    with (GEN/'story.inc').open('w',encoding='utf8') as file:
        file.write('/* Generated by tools/compile_project.py */\n')
        table(file,'Operation','operations',ops)
        table(file,'Rule','rules',groups)
        table(file,'Anim','animations',animations)
        table(file,'Definition','defs',definitions)
        table(file,'Spawn','spawns',instances)
        table(file,'Level','levels',levels)
        table(file,'Route','routes',paths)
        table(file,'Segment','segments',nodes)
        file.write('static const uint16_t pictures[]={'+','.join(map(str,pictures))+'};\n')
        file.write('static const char *const strings[] = {\n'+''.join('    '+json.dumps(s)+',\n' for s in STR)+'};\n')
        file.write('static int eval_expr(int expr){\n    switch (expr-0x70000000) {\n')
        for q,expr in enumerate(exprs):
            file.write('    case %d: return %s;\n'%(q,expr))
        file.write('    default: return 0;\n    }\n}\n')
    (GEN/'scenes.json').write_text(json.dumps(audit,indent=2),'utf8')
    print('Scenes %d, events %d, operations %d, expressions %d, animations %d, movements %d, segments %d'%(len(frames),len(groups),len(ops),len(exprs),len(animations),len(paths),len(nodes)))
    print('Expressions with division:',[e for e in exprs if '/' in e])
    print('Routes:',[(p, nodes[p[4]]) for p in paths if p[-1]])
    print('Save slots:',STR[:20])
if __name__=='__main__':build(Path(sys.argv[1]))
