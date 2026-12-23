#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Set the bundle metadata. Run before signing."""
from pathlib import Path
import sys,plistlib,json,re
bundle=Path(sys.argv[1]).resolve();fmt=sys.argv[2];minimum=sys.argv[3]
assert fmt in ('AU','VST3') and bundle.name==('Magnetic Echo 3.component' if fmt=='AU' else 'Magnetic Echo 3.vst3')
p=bundle/'Contents/Info.plist';j=plistlib.loads(p.read_bytes())
j.update(CFBundleIdentifier='com.kmaudiolab.magneticecho3.'+('au' if fmt=='AU' else 'vst3'),CFBundleShortVersionString='1.0.1',CFBundleVersion='1004',LSMinimumSystemVersion=minimum,CFBundleDisplayName='Magnetic Echo 3',CFBundleName='Magnetic Echo 3',CFBundleGetInfoString='Magnetic Echo 3 1.0.1-beta.1 — KM Audio Lab',NSHumanReadableCopyright='KM Audio Lab adaptation; includes NULL JSFX by Christos Koulaxizis (MIT).')
if fmt=='AU':
 assert len(j['AudioComponents'])==1
 a=j['AudioComponents'][0];assert (a['type'],a['subtype'],a['manufacturer'])==('aufx','MEa3','Kmal');a['name']='KM Audio Lab: Magnetic Echo 3';a['description']='Magnetic Echo 3'
else:
 m=bundle/'Contents/Resources/moduleinfo.json';data=json.loads(re.sub(r',(\s*[}\]])',r'\1',m.read_text()))
 assert {c['CID'] for c in data['Classes']}=={'ABCDEF019182FAEB4B6D616C4D456133','ABCDEF011234ABCD4B6D616C4D456133'}
 assert data['Factory Info']['Vendor']=='KM Audio Lab' and data['Version']=='1.0.1'
p.write_bytes(plistlib.dumps(j,fmt=plistlib.FMT_XML,sort_keys=False))
print('Finalized',fmt,j['CFBundleIdentifier'],'1.0.1 / 1004, macOS',minimum,'; no final signature applied')
