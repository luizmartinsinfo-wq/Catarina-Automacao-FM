import subprocess as sp, pathlib, tempfile, re, json, time
root=pathlib.Path(__file__).resolve().parent
s=(root/'src/ui/audio_processing.hpp').read_text()
master=re.search(r'case 4:f<<(.*?)break;',s,re.S).group(1)
filters=re.findall(r'"([^"\n]*)"',master)
assert len(filters)==3,filters
prefix='aformat=channel_layouts=stereo,ebur128@input=framelog=verbose'
suffix='aresample=48000,alimiter=limit=0.841395:attack=5:release=80:level=0:latency=1,ebur128@output=framelog=verbose'
normal='loudnorm=I=-9:TP=-2:LRA=7:linear=false'
common=['ffmpeg','-hide_banner','-nostdin','-nostats','-v','info','-y','-threads','1','-filter_threads','1']
def run(args):
 r=sp.run(common+args,stdout=sp.DEVNULL,stderr=sp.PIPE,text=True,timeout=1800); assert r.returncode==0,r.stderr[-2500:];return r.stderr

def measure(log,name):
 m=re.search(r'ebur128@'+name+r'[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS',log); assert m, log[-1500:];return float(m.group(1))
with tempfile.TemporaryDirectory() as d:
 d=pathlib.Path(d)
 for rate in [16000,44100,48000]:
  for vol in [-15,0]:
   log=run(['-f','lavfi','-i',f'sine=frequency=1000:sample_rate={rate}:duration=8','-af',f'volume={vol}dB,'+','.join([prefix,*filters,normal,suffix]),'-f','null','-'])
   a,b=measure(log,'input'),measure(log,'output'); assert abs(b+9)<=1.0,(a,b)
   print(f'Master {rate} Hz: {a} -> {b} LUFS',flush=True)
 # Actual MP3 for one hour at low volume; process into full-size WAV using existing commercial chain.
 src=d/'one_hour.mp3';out=d/'processed.wav';t=time.monotonic()
 run(['-f','lavfi','-i','sine=frequency=1000:sample_rate=16000:duration=3600','-af','volume=-15dB','-c:a','libmp3lame','-b:a','32k',str(src)])
 log=run(['-i',str(src),'-map','0:a:0','-vn','-sn','-dn','-af',','.join([prefix,'acompressor=threshold=0.07:ratio=3.5:attack=6:release=120:makeup=1.8',normal,suffix]),'-ac','2','-ar','48000','-c:a','pcm_s16le','-f','wav',str(out)])
 a,b=measure(log,'input'),measure(log,'output'); assert abs(b+9)<=1.0,(a,b)
 import wave
 with wave.open(str(out),'rb') as w: duration=w.getnframes()/w.getframerate();assert abs(duration-3600)<.2,duration
 assert out.stat().st_size>256*1024**2 and out.stat().st_size<3500*1024**2
 print(f'Long MP3: {src.stat().st_size} bytes -> WAV {out.stat().st_size} bytes, {duration:.3f} s, {a} -> {b} LUFS, {time.monotonic()-t:.1f}s',flush=True)
print('PASS 7 filters',flush=True)
