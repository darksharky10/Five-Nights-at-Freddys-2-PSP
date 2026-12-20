"""Import the supplied uncompressed WAVs into a seekable stereo IMA bank (Python 3.12)."""
import audioop, sys, wave, json
from pathlib import Path

def build(source, target, gen):
    target.mkdir(parents=True, exist_ok=True)
    records, ids = [], {}
    with (target / 'audio.pak').open('wb') as bank:
        bank.write(b'FN2S\x01\0\0\0')
        for path in sorted((source/'Sounds').glob('*.wav'), key=lambda p:p.stem.casefold()):
            with wave.open(str(path),'rb') as wav:
                ch = wav.getnchannels()
                bits = wav.getsampwidth()
                rate = wav.getframerate()
                pcm = wav.readframes(wav.getnframes())
                if bits == 1: pcm = audioop.bias(pcm,1,-128)
                if bits != 2: pcm = audioop.lin2lin(pcm,bits,2)
                if rate>22050:
                    pcm, _ = audioop.ratecv(pcm,2,ch,rate,22050,None)
                    rate=22050
            n=len(pcm)//(2*ch)
            pos=bank.tell()
            for c in range(ch):
                mono = pcm if ch==1 else audioop.tomono(pcm,2,1-c,c)
                if n%2: mono+=mono[-2:]
                encoded,_=audioop.lin2adpcm(mono,2,None)
                bank.write(encoded)
            ids[path.stem.casefold()]=len(records)
            records.append((pos,n,rate,ch))
    assert len(records)==66
    gen.mkdir(parents=True,exist_ok=True)
    (gen/'sounds.json').write_text(json.dumps(ids,indent=2),'utf8')
    (gen/'sound.inc').write_text('static const SoundDef sounds[] = {\n'+''.join('    {%d,%d,%d,%d},\n'%r for r in records)+'};\n#define SOUND_COUNT %d\n#define AUDIO_BYTES %d\n'%(len(records),bank.tell() if not bank.closed else (target/'audio.pak').stat().st_size), 'ascii')
    print('Sound bank:', len(ids), 'samples,', (target/'audio.pak').stat().st_size, 'bytes')
if __name__=='__main__': build(Path(sys.argv[1]), Path('PSP/GAME/FNAF2/audio'),Path('build'))
