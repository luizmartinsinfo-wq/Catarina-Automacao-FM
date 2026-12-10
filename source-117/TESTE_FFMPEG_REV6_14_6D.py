import re, subprocess, tempfile, wave, pathlib, math
p=pathlib.Path('src/ui/audio_processing.hpp').read_text()
compressors=re.findall(r'f<<"(acompressor=[^"]+)"',p)
assert len(compressors)==4
before='aformat=channel_layouts=stereo,ebur128@input=framelog=verbose'
lim=re.search(r'"(alimiter=[^"]+)"',p)[1]
end='aresample=48000,'+lim+',ebur128@output=framelog=verbose'
pat=lambda name: re.compile(r'ebur128@'+name+r'[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS')
with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d); inp=d/'original.wav'; out=d/'processado.wav'
    subprocess.run(['ffmpeg','-v','error','-y','-f','lavfi','-i','sine=frequency=440:duration=6:sample_rate=48000','-af','volume=-18dB',str(inp)],check=True)
    original=inp.read_bytes()
    for name,chain in [('Ganho +12 dB','volume=12dB'),('Ganho -12 dB','volume=-12dB'),('Ganho +20 dB','volume=20dB')]+[(f'Compressor {n+1} / LUFS -14',f'{c},loudnorm=I=-14:TP=-2:LRA=7:linear=false,volume=0dB') for n,c in enumerate(compressors)]:
        run=subprocess.run(['ffmpeg','-hide_banner','-nostdin','-nostats','-v','info','-y','-threads','1','-filter_threads','1','-i',str(inp),'-map','0:a:0','-vn','-sn','-dn','-af',','.join([before,chain,end]),'-ac','2','-ar','48000','-c:a','pcm_s16le','-f','wav',str(out)],capture_output=True,text=True,check=True)
        a=float(pat('input').search(run.stderr)[1]);b=float(pat('output').search(run.stderr)[1]);
        with wave.open(str(out)) as w: secs=w.getnframes()/w.getframerate(); assert w.getnchannels()==2; assert abs(secs-6)<.015
        assert inp.read_bytes()==original
        if name.startswith('Ganho'): assert abs((b-a)-float(name.split()[1]))<.25
        else: assert abs(b+14)<1.0
        print(f'{name}: {a:.1f} -> {b:.1f} LUFS, diferença {b-a:+.1f} dB, duração {secs:.3f}s, original intacto')
