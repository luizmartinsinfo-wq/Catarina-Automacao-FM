"""Offline FFmpeg integration simulation, without Qt/Windows. Run from source root."""
import hashlib, math, pathlib, re, shutil, subprocess, tempfile, wave

src = pathlib.Path(__file__).resolve().parent / 'src/ui/audio_processing.hpp'
code = src.read_text(encoding='utf-8')
compressors = re.findall(r'f<<"(acompressor=[^"]+)"', code)
assert len(compressors) == 4
limiter = re.search(r'"(alimiter=[^"]+)"', code)[1]
assert 'QTemporaryDir temp(' in code and 'QFile output(partial)' in code
assert 'QTemporaryFile temp(' not in code
ffmpeg = shutil.which('ffmpeg')
assert ffmpeg, 'FFmpeg ausente no PATH'
base = ['-hide_banner', '-nostdin', '-nostats', '-v', 'info', '-y', '-threads', '1', '-filter_threads', '1']
head = 'aformat=channel_layouts=stereo,ebur128@input=framelog=verbose'
tail = 'aresample=48000,' + limiter + ',ebur128@output=framelog=verbose'
normalize = 'loudnorm=I=-14:TP=-2:LRA=7:linear=false'
measure = lambda n: re.compile(r'ebur128@'+n+r'[^\n]*Summary:\s*Integrated loudness:\s*I:\s*(-?[0-9]+(?:\.[0-9]+)?)\s*LUFS')
formats = {'mp3':'libmp3lame', 'wav':'pcm_s16le', 'flac':'flac', 'ogg':'libvorbis', 'aac':'aac', 'm4a':'aac', 'wma':'wmav2', 'opus':'libopus'}
profiles = {'ganho +12':'volume=12dB', 'radio -14':compressors[1]+','+normalize+',volume=0dB', 'radio -14 +5':compressors[1]+','+normalize+',volume=5dB'}

def run(args):
    return subprocess.run([ffmpeg, *args], check=True, capture_output=True, text=True)
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

with tempfile.TemporaryDirectory(prefix='catarina-formatos-') as temp:
    root=pathlib.Path(temp); cache=root/'CacheAudioProcessadoD1'; cache.mkdir()
    for ext, encoder in formats.items():
        original=root/f'Previsão do tempo - manhã.{ext}'
        run(['-v','error','-y','-f','lavfi','-i','sine=frequency=440:duration=6:sample_rate=48000','-af','volume=-18dB','-ac','2','-c:a',encoder,str(original)])
        original_sha=sha(original)
        for name, fx in profiles.items():
            target=cache/(hashlib.sha256((ext+name).encode()).hexdigest()+'.wav')
            with tempfile.TemporaryDirectory(prefix='pending-', dir=cache) as work:
                partial=pathlib.Path(work)/'processed.wav'
                log=run([*base,'-i',str(original),'-map','0:a:0','-vn','-sn','-dn','-af',','.join([head,fx,tail]),'-ac','2','-ar','48000','-c:a','pcm_s16le','-f','wav',str(partial)]).stderr
                a=float(measure('input').search(log)[1]); b=float(measure('output').search(log)[1]);
                with partial.open('rb') as f: header=f.read(12)
                assert header[:4]==b'RIFF' and header[8:]==b'WAVE'
                assert not target.exists()
                partial.rename(target) # same-filesystem publication, not a Qt/Windows test
                assert not partial.exists() and target.exists()
            with wave.open(str(target)) as w:
                secs=w.getnframes()/w.getframerate(); assert w.getnchannels()==2 and w.getframerate()==48000 and w.getsampwidth()==2
                assert abs(secs-6)<.15, (ext,secs)
                import array
                samples=array.array('h',w.readframes(w.getnframes())); peak=20*math.log10(max(abs(x) for x in samples)/32768)
                assert peak<=-1.45, (ext,peak)
            assert sha(original)==original_sha
            if name=='ganho +12': assert abs(b-a-12)<.3, (ext,a,b)
            elif name=='radio -14': assert abs(b+14)<1, (ext,a,b)
            else: assert abs(b+9)<1, (ext,a,b)
            print(f'{ext.upper():4} | {name:13} | {a:5.1f} -> {b:5.1f} LUFS | delta {b-a:+5.1f} dB | {secs:.3f}s | pico {peak:.1f} dBFS | original intacto',flush=True)
    assert len(list(cache.glob('*.wav')))==len(formats)*len(profiles)
    assert not list(cache.glob('pending-*'))
print('PASS: 24 casos de processamento e publicação simulada, 8 formatos; Linux/FFmpeg, não Qt/Windows.')
