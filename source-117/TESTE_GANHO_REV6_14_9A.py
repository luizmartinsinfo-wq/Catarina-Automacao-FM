import pathlib,re,subprocess,math
src=(pathlib.Path(__file__).parent/'src/ui/audio_processing.hpp').read_text()
lim=re.search(r'"(alimiter=limit=0\.966051[^"\n]+)"',src).group(1)
base='aformat=channel_layouts=stereo,ebur128@input=framelog=verbose'
for amplitude,gain in [(-30,0),(-30,12),(-30,24),(-30,36),(-30,60),(-12,20),(-12,40),(0,20)]:
    cmd=['ffmpeg','-hide_banner','-nostdin','-nostats','-v','info','-f','lavfi','-i','sine=frequency=1000:sample_rate=48000:duration=5','-af',f'volume={amplitude}dB,{base},volume={gain}dB,aresample=48000,{lim},ebur128@output=framelog=verbose,volumedetect','-f','null','-']
    r=subprocess.run(cmd,capture_output=True,text=True,timeout=30);assert r.returncode==0,r.stderr[-2000:]
    def measure(name):return float(re.search(r'ebur128@'+name+r'[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS',r.stderr).group(1))
    a,b=measure('input'),measure('output');peak=float(re.search(r'max_volume: (-?[0-9.]+) dB',r.stderr).group(1));assert peak<=0
    if amplitude==-30 and gain in (0,12,24,36):assert abs(b-a-gain)<0.6,(a,b,gain)
    print(f'Original {a:5.1f} LUFS | ganho pedido {gain:+3} dB | tratado {b:5.1f} LUFS | pico {peak:4.1f} dBFS')
print('PASS 8 filtros; sinal sintetico, sem Qt/Windows.')
