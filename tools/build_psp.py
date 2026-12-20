"""Build the native PRX and EBOOT. Works without a separate installation of make."""
from pathlib import Path
import os,sys,subprocess,shutil,struct,hashlib
ROOT=Path(__file__).resolve().parents[1]
os.chdir(ROOT)
def run(*items):
    subprocess.run([str(x) for x in items],check=True)
def build(test=False):
    sdk=Path(os.environ['PSPDEV']).resolve()/'psp'
    os.environ['PATH']=str(sdk.parent/'bin')+os.pathsep+os.environ.get('PATH','')
    sd=(sdk/'sdk').as_posix()
    name='probe' if test else 'fnaf2'
    out=Path('build')/name
    out.mkdir(parents=True,exist_ok=True)
    target=out/'EBOOT.PBP' if test else Path('PSP/GAME/FNAF2/EBOOT.PBP')
    target.parent.mkdir(parents=True,exist_ok=True)
    options=['-std=gnu99','-G0','-O2','-fno-strict-aliasing','-ffunction-sections','-fdata-sections','-Wall','-Wextra','-D_PSP_FW_VERSION=600','-Isrc','-Ibuild','-I'+sdk.as_posix()+'/include','-I'+sd+'/include']
    if test:options+=['-DTEST_BUILD','-Itests']
    objects=[]
    for src in ['main','engine','audio','save','video_psp']:
        obj=out/(src+'.o')
        run('psp-gcc',*options,'-c','src/'+src+'.c','-o',obj.as_posix())
        objects.append(obj.as_posix())
    stem=out.as_posix()+'/'+name
    run('psp-gcc','-G0','-L'+sdk.as_posix()+'/lib','-L'+sd+'/lib','-specs='+sd+'/lib/prxspecs',
        '-Wl,-q,-T'+sd+'/lib/linkfile.prx','-Wl,-zmax-page-size=128','-Wl,--gc-sections',
        '-o',stem+'.elf',*objects,sd+'/lib/prxexports.o','-lpspgu','-lpspaudio','-lpsppower','-lpspdebug',
        '-lpspdisplay','-lpspge','-lpspctrl','-lpspnet','-lpspnet_apctl','-lm')
    run('psp-fixup-imports',stem+'.elf')
    run('psp-size',stem+'.elf')
    run('psp-prxgen',stem+'.elf',stem+'.prx')
    sfo=out.as_posix()+'/PARAM.SFO'
    run('mksfoex','-d','MEMSIZE=0','FNAF 2 hardware test' if test else "Five Nights at Freddy's 2",sfo)
    snd=ROOT/'art'/'SND0.AT3'
    snd_arg=snd.as_posix() if snd.exists() else 'NULL'
    run('pack-pbp',target.as_posix(),sfo,'build/ICON0.PNG','NULL','NULL','build/PIC1.PNG',snd_arg,stem+'.prx','NULL')
    pbp=target.read_bytes()
    assert pbp[:4]==b'\0PBP'
    offsets=struct.unpack_from('<8I',pbp,8)
    assert sorted(offsets)==list(offsets) and offsets[0]==40 and offsets[-1]<=len(pbp)
    assert pbp[offsets[6]:offsets[6]+4]==b'\x7fELF'
    print(target,len(pbp),hashlib.sha256(pbp).hexdigest())
if __name__=='__main__':build('--test' in sys.argv)
