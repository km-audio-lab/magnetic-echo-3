#!/usr/bin/env python3
"""Read-only validation of the reference mode contract and unique parameter IDs."""
import json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
m=json.loads((root/'spec/mode_matrix.json').read_text())['machine_modes']
p=json.loads((root/'spec/parameter_manifest.json').read_text())['parameters']
assert len(m)==9, f'Expected exactly 9 machine modes, got {len(m)}'
assert len({(x['machine'],x['mode']) for x in m})==9
assert {x['machine'] for x in m}=={'fixed','multi','single'}
expected={('fixed','A'):[1],('fixed','B'):[2],('fixed','C'):[3],('multi','A'):[1,2],('multi','B'):[2,3],('multi','C'):[1,3],('single','A'):[1],('single','B'):[1],('single','C'):[1]}
for x in m:
    k=(x['machine'],x['mode'])
    assert x['active_heads']==expected[k],f'Unexpected head set for {k}'
    assert x['sos']==(k==('single','C')),f'SOS incorrectly enabled for {k}'
    if k[0]=='multi': assert x['time_mechanism']=='motor_speed'
    if k[0]=='single': assert x['time_mechanism'] in ('record_head_position','sound_on_sound')
assert len({x['id'] for x in p})==len(p)
assert all(x['id'] and 'type' in x for x in p)
required={'machine','machine_mode','time','mix','repeats','wow_flutter','tape_age','spring','tape_crinkle','tape_bias','low_end_contour','tap_tempo','sos_erase'}
assert required.issubset({x['id'] for x in p})
print(f'PASS_SPEC_CONTRACT: 9 modes, {len(p)} unique parameters; head geometry/SOS mapping checked')
