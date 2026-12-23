#!/usr/bin/env python3
"""Generate deterministic 16-bit PCM WAVs, no third-party libraries required."""
import wave,math,struct,random
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root/'tests'/'generated_fixtures'
out.mkdir(parents=True, exist_ok=True)
rng=random.Random(19076)

def write(name,sr,sec,nchan,calc):
    path=out/name
    frames=int(sr*sec)
    with wave.open(str(path),'wb') as w:
        w.setnchannels(nchan);w.setsampwidth(2);w.setframerate(sr)
        for pos in range(0,frames,1024):
            end=min(frames,pos+1024)
            payload=bytearray()
            for n in range(pos,end):
                xs=calc(n/sr,n,sr)
                if nchan==1: xs=(xs,)
                for x in xs:
                    v=max(-1,min(1,float(x)))
                    payload.extend(struct.pack('<h',int(round(v*32000))))
            w.writeframesraw(payload)
    print(f'{path.name}  {sr} Hz  {nchan} channel(s)  {sec:.1f}s')

def impulse(t,n,sr):
    return 0.75 if abs(t-0.25)<0.5/sr else 0.0

def burst(t,n,sr):
    if not 0.4<=t<2.8: return 0.
    x=t-0.4
    env=(1-math.exp(-x*80))*math.exp(-x*1.5)
    return 0.6*env*(0.55*math.sin(2*math.pi*220*x)+0.30*math.sin(2*math.pi*440*x)+0.15*math.sin(2*math.pi*660*x))

def stereo(t,n,sr):
    if t<.3 or t>3.3:return (0.,0.)
    x=t-.3
    return (0.28*math.sin(2*math.pi*440*x),0.28*math.sin(2*math.pi*659.255*x))

def silence(t,n,sr):return 0.0

def dc(t,n,sr):return 0.02
for sr in (44100,48000,96000):
    length=2 if sr==96000 else 4
    write(f'impulse_{sr}_mono.wav',sr,length,1,impulse)
    write(f'pluck_{sr}_mono.wav',sr,length,1,burst)
write('stereo_lr_48000.wav',48000,4,2,stereo)
write('silence_48000.wav',48000,2,1,silence)
write('dc_48000.wav',48000,2,1,dc)
print('PASS_FIXTURE_GENERATION')
