#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Check isolated REAPER project renders for recall, audio differences and bypass."""
from pathlib import Path
import csv
import sys

import numpy as np
from scipy.io import wavfile

root=Path(sys.argv[1])
sr=48000


def read(name):
    rate, buf=wavfile.read(root/name)
    assert rate==sr and buf.shape==(sr*4,2)
    assert np.isfinite(buf).all()
    scale=float(-np.iinfo(buf.dtype).min) if np.issubdtype(buf.dtype,np.integer) else 1.0
    return buf.astype('f8')/scale


def delta(a,b):
    return np.max(np.abs(a-b))


source=read('reference-input.wav')
dry,fixed,multi,auto=(read(f'magnetic-reaper-{name}.wav') for name in ('dry','fixed','multi','automation'))
repeat=read('magnetic-reaper-automation-first.wav')
early=slice(int(.15*sr),int(1.32*sr))
late=slice(int(1.62*sr),int(3.93*sr))
assert delta(dry,source)<=1.21e-7
assert delta(fixed,multi)>.003 and min(delta(fixed,dry),delta(multi,dry))>.01
assert delta(auto[early],multi[early])<=1.21e-7
assert delta(auto[late],dry[late])<=1.21e-7
assert np.array_equal(auto,repeat)
with (root/'results.csv').open('w',newline='') as file:
    rows=csv.writer(file)
    rows.writerow(('case','channel_samples','peak','difference_from_dry','difference_from_multi'))
    for label,buf in (('dry',dry),('fixed',fixed),('multi',multi),('automation',auto)):
        rows.writerow((label,buf.size,np.max(np.abs(buf)),delta(buf,dry),delta(buf,multi)))
print(f'PASS Fixed/Multi comparison {delta(fixed,multi):.8g}; dry input null {delta(dry, source):.8g}')
print(f'PASS real host bypass at 1.45 s. Early active null {delta(auto[early],multi[early]):.9g}, late dry null {delta(auto[late],dry[late]):.9g}')
print(f'PASS {auto.size} identical samples on repeat render of the saved project')
