"""Testes isolados do filtro; não executam a GUI Qt nem simulam o monitor de pasta."""
import subprocess, re, tempfile, pathlib

def ff(*args):
    return subprocess.run(['ffmpeg','-hide_banner','-nostdin','-nostats','-v','info','-y',*map(str,args)],capture_output=True,text=True,check=True).stderr

def lufs(log,name):
    m=re.search(r'ebur128@'+name+r'[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS',log)
    assert m,log[-2000:]
    return float(m.group(1))

with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d)
    for source_db in [-20,0,16]:
        source=d/f'in{source_db}.wav'
        ff('-f','lavfi','-i','sine=frequency=440:sample_rate=48000:duration=6','-af',f'volume={source_db}dB','-ac',2,source)
        original=source.read_bytes()
        base='aformat=channel_layouts=stereo,ebur128@input=framelog=verbose'
        measured=lufs(ff('-i',source,'-af',base,'-f','null','-'),'input')
        for mode in ['normalizar','somente aumentar']:
            target=-9
            active=mode=='normalizar' or measured<target-.5
            effects='acompressor=threshold=0.07:ratio=3.5:attack=6:release=120:makeup=1.8,loudnorm=I=-9.00:TP=-2:LRA=7:linear=false' if active else 'volume=0.00dB'
            filt=base+','+effects+',aresample=48000,alimiter=limit=0.841395:attack=5:release=80:level=0:latency=1,ebur128@output=framelog=verbose'
            dest=d/'out.wav';log=ff('-i',source,'-af',filt,'-ac',2,'-ar',48000,'-c:a','pcm_s16le',dest)
            out=lufs(log,'output');expected=target if active else measured
            assert abs(out-expected)<=1.0,(mode,measured,out,expected)
            assert source.read_bytes()==original
            print(f'{mode}: {measured:.1f} -> {out:.1f} LUFS (esperado {expected:.1f}) OK')
print('6/6 casos de filtro aprovados; originais intactos.')
