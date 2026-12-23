#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Use the VST3 binary to render the kit audio, save dry pairs and measure levels."""
import argparse
import csv
from pathlib import Path
import re
import subprocess
import tempfile

import numpy as np
from scipy.io import wavfile


def convert(x):
    if x.dtype.kind in 'iu':
        return x.astype(np.float32) / float(-np.iinfo(x.dtype).min)
    return x.astype(np.float32)


def rms(audio):
    return np.sqrt(np.mean(np.asarray(audio, dtype='f8')**2))


def db(x):
    return 20*np.log10(max(float(x), 1e-20))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('probe','module','dry_fixtures','output'):
        parser.add_argument(name,type=lambda path:Path(path).resolve())
    args=parser.parse_args()
    presets=re.findall(r'^\s*\{"([^"]+)",(?:with|defaults)\(', (Path(__file__).resolve().parent.parent/'src/MagneticParams.hpp').read_text(),re.M)
    assert len(presets)==14
    args.output.mkdir(parents=True,exist_ok=False)
    metrics=[]
    with tempfile.TemporaryDirectory(prefix='magnetic-render-') as tmp:
        workspace=Path(tmp)
        raw_input,raw_output=workspace/'dry.f32',workspace/'wet.f32'
        for fs,indices in ((44100,[0,1,5,8]),(48000,list(range(14))), (96000,[3,4,6,8,9])):
            rate,pluck=wavfile.read(args.dry_fixtures/f'pluck_{fs}_mono.wav')
            assert rate==fs
            dry=np.zeros((int(fs*6.2),2),dtype='<f4')
            samples=convert(pluck)
            dry[:samples.shape[0],0]=samples
            dry[:samples.shape[0],1]=samples
            group=args.output/f'{fs}_Hz'
            group.mkdir()
            wavfile.write(group/'00_Dry_Plucks.wav',fs,dry)
            dry.tofile(raw_input)
            for i in indices:
                name=presets[i]
                basename=re.sub(r'[^A-Za-z0-9]+','_',name).strip('_')
                wav=group/f'{i+1:02d}_{basename}.wav'
                subprocess.run([args.probe,'--render',args.module,str(i),str(fs),raw_input,raw_output],check=True)
                wet=np.fromfile(raw_output,dtype='<f4').reshape(dry.shape)
                assert np.isfinite(wet).all() and np.max(np.abs(wet))<1.0,(name,fs,np.max(np.abs(wet)))
                delta=np.max(np.abs(wet-dry))
                tail=rms(wet[samples.shape[0]:])
                assert delta>.001 and np.max(np.abs(wet))>.02,(name,fs,delta)
                if i==8:
                    assert np.max(np.abs(wet-dry))>.001 and tail>1e-6
                wavfile.write(wav,fs,wet)
                metrics.append((fs,wav.name,name,db(np.max(np.abs(wet))),db(rms(wet)),db(tail),delta))
                if fs==48000 and i in (0,4,8,9,11):
                    matched=wet*(rms(dry)/rms(wet))
                    assert np.max(np.abs(matched))<1.0
                    wavfile.write(group/f'{i+1:02d}_{basename}_RMS_Matched.wav',fs,matched.astype('<f4'))

        group=args.output/'48000_Hz'
        fs=48000
        t=np.arange(int(fs*6.2))/fs
        duration=1.0
        lead=.22*np.sin(2*np.pi*329.63*t)*np.minimum(1.,t*90)*np.clip((duration-t)*18,0,1)
        sweep_input=np.column_stack((lead,lead)).astype('<f4')
        wavfile.write(group/'15_Motor_Sweep_Dry.wav',fs,sweep_input)
        sweep_input.tofile(raw_input)
        subprocess.run([args.probe,'--render',args.module,'0',str(fs),raw_input,raw_output,'--sweep'],check=True)
        bent=np.fromfile(raw_output,dtype='<f4').reshape(sweep_input.shape)
        peak=np.max(np.abs(bent))
        assert np.isfinite(bent).all() and .015<peak<1.0
        wavfile.write(group/'16_Motor_Sweep_Wet.wav',fs,bent)
        metrics.append((fs,'16_Motor_Sweep_Wet.wav','Native Time automation',db(peak),db(rms(bent)),db(rms(bent[fs:])),np.max(np.abs(bent-sweep_input))))

    with (args.output/'render_metrics.csv').open('w',newline='') as fp:
        writer=csv.writer(fp)
        writer.writerow(('rate_hz','filename','preset_or_action','peak_dbfs','rms_dbfs','tail_rms_dbfs','dry_difference_peak'))
        writer.writerows(metrics)
    print(f'PASS {len(metrics)} native VST3 processed examples, {len(list(args.output.rglob("*.wav")))} listening WAVs')


if __name__=='__main__':
    main()
