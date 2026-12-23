#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
from pathlib import Path
import hashlib
import json

root=Path(__file__).resolve().parents[2]
data=json.loads((root/'source_manifest.json').read_text())
records=data['null_jsfx']['files']+[data['framework']]
for record in records:
    path=root/record['path']
    assert path.is_file(),record['path']
    assert hashlib.sha256(path.read_bytes()).hexdigest()==record['sha256'],record['path']
print(f'PASS {len(records)} upstream source and complete framework hashes')
