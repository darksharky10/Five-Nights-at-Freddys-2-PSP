"""Convert the supplied numbered image bank to PSP GU indexed and true-color surfaces.
Keep original hit geometry separate from the downsampled display texture."""
import sys, json, os, struct
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
import numpy as np
import mfa
import decode

def bitmask(a, masks, wanted):
    if not wanted or int(a.min())>=128: return -1
    mask=np.packbits(a>=100,axis=1,bitorder='little')
    pos=len(masks)
    masks.extend(mask.tobytes())
    return pos

def surface(im, full, linear):
    W,H=im.size
    w,h=(max(1,round(W*480/1024)), max(1,round(H*272/768)))
    if full: w,h=W,H
    im=im.resize((w,h),Image.Resampling.LANCZOS if linear else Image.Resampling.NEAREST)
    if w*h<6000 or full:
        pixels=np.array(im,dtype=np.uint8)
        return w,h,3,b'',np.pad(pixels,((0,0),(0,(-w)%4),(0,0)),mode='edge').tobytes()
    # Large surfaces use GU_PSM_T8, with a 32-bit per-surface palette.
    # Preserve the precision of dark gradients. Use full 32-bit alpha for soft edges.
    lo,hi=im.getextrema()[3]
    if lo==hi or (hi-lo<=4 and lo>170):
        pi=im.convert('RGB').quantize(colors=256,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
        table=np.zeros((256,4),np.uint8)
        pal=np.array(pi.getpalette(),np.uint8).reshape(-1,3)
        table[:len(pal),:3]=pal
        table[:,3]=(lo+hi)//2
    else:
        pi=im.quantize(colors=256,method=Image.Quantize.FASTOCTREE,dither=Image.Dither.NONE)
        table=np.zeros((256,4),np.uint8)
        arr=np.array(im).reshape(-1,4)
        ids=np.asarray(pi).ravel()
        choices,idx=np.unique(ids,return_index=True)
        table[choices]=np.asarray(pi.convert('RGBA')).reshape(-1,4)[idx]
    return w,h,5,table.tobytes(),np.pad(np.asarray(pi),((0,0),(0,(-w)%16)),mode='edge').tobytes()

def font_file(gen):
    # A portable bitmap font for the PSP-only controls dialog and dynamic source strings.
    fonts=[Path(os.environ.get('WINDIR','C:/Windows'))/'Fonts'/s for s in ('arialbd.ttf','tahomabd.ttf')]
    fonts += [Path('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf')]
    path=next((x for x in fonts if x.exists()),None)
    assert path,'Install DejaVu Sans Bold to regenerate the bitmap font'
    font=ImageFont.truetype(str(path),11)
    rows=[]
    for c in range(32,127):
        image=Image.new('L',(16,14))
        ImageDraw.Draw(image).text((0,-1),chr(c),fill=255,font=font)
        a=np.array(image)
        w=max(2,min(16,round(font.getlength(chr(c)))+1))
        rows.append([w]+[sum(int(v>94)<<n for n,v in enumerate(row)) for row in a])
    (gen/'font.inc').write_text('static const unsigned short glyphs[95][15]={\n'+''.join('{'+','.join(map(str,row))+'},\n' for row in rows)+'};\n','ascii')

def export(source,gen,target):
    gen.mkdir(exist_ok=True,parents=True)
    target.mkdir(exist_ok=True,parents=True)
    mfa.load(source)
    font_file(gen)
    masks=bytearray()
    allids,needsmask,pixels,hot=set(),set(),set(),set()
    for fr in range(27):
        scene=decode.scene(fr)
        tests=set()
        for flags,conditions,actions in scene['events']:
            for ty,op,oid,f,f2,o,ps in conditions:
                if ty==2 and op in (-4,-23):tests.add(oid)
                for t,r in ps:
                    if t==1:tests.add(int.from_bytes(r[2:4],'little'))
        for oid,d in scene['objects'].items():
            ids=set(d['images'])
            for row in d['animations']:ids.update(row[-1])
            allids.update(ids)
            if oid in tests or d['obstacle']==1:needsmask.update(ids)
            if fr in (19,20,21,22,23,24,25) and oid!=156:pixels.update(ids)
            if fr==3 and oid in (97,98,105,106,104,78,95,109,110,47,82,107,174,165):hot.update(ids)
    info=decode.imginfo()
    assert allids<=info.keys(),allids-info.keys()
    records=[]
    sizes={}
    with (target/'images.pak').open('wb') as bank:
        bank.write(b'FN2G\x01\0\0\0'+bytes(56))
        for num in range(max(info)+1):
            if num not in info:
                records.append([0]*12)
                continue
            W,H,hx,hy,ax,ay=info[num]
            with Image.open(source/'Images'/f'{num}.png') as src: im=src.convert('RGBA')
            assert im.size==(W,H),(num,W,H,im.size)
            mask=bitmask(np.asarray(im)[:,:,3],masks,num in needsmask)
            w,h,fmt,palette,data=surface(im,W<=160 and H<=160,num not in pixels or W>=600)
            offset=bank.tell()
            bank.write(palette)
            bank.write(data)
            bank.write(bytes((-bank.tell())%64))
            size=bank.tell()-offset
            records.append([offset,size,mask,W,H,hx,hy,w,h,len(data)//h//(4 if fmt==3 else 1),fmt,int(num in hot)])
            sizes[num]=size
            if num%100==0:print('Graphics',num,bank.tell(),flush=True)
        total=bank.tell()
    (target/'hits.pak').write_bytes(masks)
    (gen/'images.inc').write_text('static const ImageDef images[]={\n'+''.join('    {'+','.join(map(str,r))+'},\n' for r in records)+'};\n#define IMAGE_COUNT %d\n#define GRAPHICS_BYTES %d\n#define MASK_BYTES %d\n'%(len(records),total,len(masks)),'ascii')
    print('Packed',len(info),'used',len(allids),'bytes',total,'max',max(sizes.values()),'masks',len(masks),'hot',sum(sizes[n] for n in hot))
    print('Unused',sorted(info.keys()-allids))
    # PSP shell artwork. Keep the in-game title scene untouched.
    # Optional art/ overrides are used only for ICON0.PNG and PIC1.PNG.
    project_root=Path(__file__).resolve().parents[1]
    icon_override=project_root/'art'/'icon.png'
    pic_override=project_root/'art'/'menu_background.png'
    if icon_override.exists():
        with Image.open(icon_override) as icon:
            icon.convert('RGB').resize((80,80),Image.Resampling.LANCZOS).save(gen/'ICON0.PNG')
    else:
        f=decode.scene(1)
        bg=f['objects'][10]['animations'][0][-1][0]
        with Image.open(source/'Images'/f'{bg}.png') as img:
            img.convert('RGB').crop((max(img.width-768,0),0,img.width,min(img.height,768))).resize((80,80),Image.Resampling.LANCZOS).save(gen/'ICON0.PNG')
    if pic_override.exists():
        with Image.open(pic_override) as pic:
            pic.convert('RGB').resize((480,272),Image.Resampling.LANCZOS).save(gen/'PIC1.PNG')
    else:
        f=decode.scene(1)
        bg=f['objects'][10]['animations'][0][-1][0]
        with Image.open(source/'Images'/f'{bg}.png') as img:
            img=img.convert('RGB')
            img.crop((max(img.width-768,0),0,img.width,min(img.height,768))).resize((362,272),Image.Resampling.LANCZOS)
            canvas=Image.new('RGB',(480,272),(0,0,0)); canvas.paste(img,(59,0))
            title=f['objects'][11]['animations'][0][-1][0]
            with Image.open(source/'Images'/f'{title}.png') as head:
                head=head.convert('RGBA')
                hdr=head.resize((round(head.width*272/768),round(head.height*272/768)),Image.Resampling.LANCZOS)
                canvas.paste(hdr,(90,12),hdr)
            canvas.save(gen/'PIC1.PNG')
if __name__=='__main__':export(Path(sys.argv[1]), Path('build'), Path('PSP/GAME/FNAF2/assets'))
