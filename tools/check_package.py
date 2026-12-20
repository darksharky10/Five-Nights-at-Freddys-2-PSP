from pathlib import Path
import struct,sys,hashlib
def check(path):
    pbp=Path(path).read_bytes()
    assert pbp[:4]==b'\0PBP'
    offsets=struct.unpack_from('<8I',pbp,8)
    assert sorted(offsets)==list(offsets) and offsets[0]==40 and offsets[-1]<=len(pbp)
    assert pbp[offsets[6]:offsets[6]+4]==b'\x7fELF'
    psf=pbp[offsets[0]:offsets[1]]
    assert psf[:4]==b'\0PSF'
    key_at,data_at,num=struct.unpack_from('<3I',psf,8)
    values={}
    for i in range(num):
        k,typ,length,cap,start=struct.unpack_from('<HHIII',psf,20+i*16)
        key=psf[key_at+k:].split(b'\0',1)[0].decode('utf8')
        data=psf[data_at+start:data_at+start+length]
        values[key]=int.from_bytes(data,'little') if typ==0x404 else data.split(b'\0',1)[0].decode('utf8')
    print(path,values)
    print('sha256',hashlib.sha256(pbp).hexdigest())
    assert values.get('BOOTABLE')==1, 'Expected integer BOOTABLE=1'
    assert values.get('MEMSIZE',0)==0
    assert values.get('CATEGORY')=='MG'
    return values
if __name__=='__main__':check(sys.argv[1])
