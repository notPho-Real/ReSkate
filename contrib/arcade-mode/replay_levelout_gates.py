"""Replay signed prerequisite timing from retained captures without hardware."""
import argparse
import hashlib
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_predicates import level_out_ready


def replay(path):
    raw = path.read_bytes()
    data = json.loads(raw)
    gate = data['trial']['delivery_timing']['conditions'][0]
    assert gate['reason'] == 'approach_release' and gate['status'] == 'READY'
    origin, owner = gate['last'], data['before']['owner']
    start = data['trial_start_ns']
    shift = gate['shift_ms']
    windows = {'ascent': (1050+shift, 1750+shift), 'descent': (2350+shift, 3050+shift)}
    result = {}
    for phase, (begin, end) in windows.items():
        rows = [row for row in data['samples'] if begin <= (row['ns']-start)/1e6 <= end
                and level_out_ready(row, row['ns'], owner, phase, origin)]
        assert rows, 'No qualified native row within bounded ' + phase + ' gate'
        result[phase] = {'qualified_rows': len(rows), 'first_ms': (rows[0]['ns']-start)/1e6,
                         'gate_start_ms': begin, 'gate_deadline_ms': end}
    return {'capture': path.name, 'sha256': hashlib.sha256(raw).hexdigest(), 'windows': result,
            'native_executed': False, 'native_acceptance': 'unverified'}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', nargs='+', type=Path)
    args = parser.parse_args()
    print(json.dumps([replay(path) for path in args.capture], indent=2))
