"""Regression test for actual filter literals in audio_processing.hpp. Linux/FFmpeg, not Qt playback."""
import pathlib, re, subprocess, tempfile, wave, array, math
src=(pathlib.Path(__file__).parent/'src/ui/audio_processing.hpp').read_text()
soft=re.search(r'"(asoftclip=[^"\n]+)"',src).group(1)
lim=re.search(r'"(alimiter=limit=0\.966051[^"\n]+)"',src).group(1)
base='aformat=channel_layouts=stereo,ebur128@input=framelog=verbose'
assert 'return p.target;' in src and 'volume=%1dB:precision=double' in src

def run(args):
    p=subprocess.run(['ffmpeg','-hide_banner','-nostdin','-nostats','-v','info','-y']+args,capture_output=True,text=True,timeout=60)
    assert p.returncode==0,p.stderr[-2500:]; return p.stderr

def measure(log,n):return float(re.search(r'ebur128@'+n+r'[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9.]+)\s*LUFS',log).group(1))
def read(p):
    with wave.open(str(p),'rb') as w:
        assert w.getsampwidth()==2 and w.getframerate()==48000 and w.getnchannels()==2
        return array.array('h',w.readframes(w.getnframes()))
def rms(a,start,end):
    s=a[int(start*96000):int(end*96000)];return 20*math.log10(max(1e-12,math.sqrt(sum((x/32768)**2 for x in s)/len(s))))
with tempfile.TemporaryDirectory() as d:
    d=pathlib.Path(d); original=d/'voz_pico.wav'
    # Synthetic sustained low-level voice-like harmonic mixture + 10 ms isolated peak.
    samples=array.array('h')
    for i in range(48000*6):
        t=i/48000; x=0.018*(math.sin(2*math.pi*180*t)+.35*math.sin(2*math.pi*760*t))
        if 3<=t<3.01:x+=.85*math.sin(2*math.pi*1000*t)
        samples.append(round(x*32767))
    with wave.open(str(original),'wb') as w:w.setparams((1,2,48000,0,'NONE','not compressed'));w.writeframes(samples.tobytes())
    mp3=d/'voz_pico.mp3';run(['-i',str(original),'-c:a','libmp3lame','-b:a','192k',str(mp3)])
    for inp in [original,mp3]:
        for gain,norm in [(12,False),(24,False),(36,False),(48,False),(60,False),(5,True),(24,True)]:
            out=d/'out.wav';f=base+(',loudnorm=I=-14:TP=-2:LRA=7:linear=false' if norm else '')+f',aresample=48000,aformat=sample_fmts=dblp,volume={gain}dB:precision=double,{soft},{lim},ebur128@output=framelog=verbose'
            log=run(['-i',str(inp),'-af',f,'-ac','2','-ar','48000','-c:a','pcm_s16le',str(out)])
            a,b=measure(log,'input'),measure(log,'output');y=read(out); peak=20*math.log10(max(abs(x) for x in y)/32768)
            pre=rms(y,2.5,2.9);post=rms(y,3.08,3.48)
            assert abs(len(y)/96000-6)<.02,(len(y),inp)
            assert peak<=-.2,peak
            if not norm:assert abs(pre-post)<.6,(pre,post,gain,inp)
            if gain==24 and not norm:assert pre>-23 and b>a+10,(a,b,pre)
            print(f'{inp.suffix} {"normalizado" if norm else "direto"} +{gain} dB: {a:.1f} -> {b:.1f} LUFS; pico {peak:.2f} dBFS; RMS antes/depois {pre:.2f}/{post:.2f}')
    print('PASS 14 casos; pico isolado sem abaixar trecho posterior no ganho direto.')
