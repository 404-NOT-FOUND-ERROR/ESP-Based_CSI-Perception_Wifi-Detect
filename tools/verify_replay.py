#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check the offline viewer against the end-to-end C replay and product rules."""
import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MARKER = '<script type="application/json" id="trace">'
FIELDS = ['ms', 'radar', 'state', 'glance', 'busy', 'moving', 'online', 'touch', 'csi_activity']
NAMES = ['return', 'pass', 'meditate', 'rotate', 'outage', 'touch', 'radio']


def check(data):
    assert data['schema'] == 'deskbot.desk-replay.v1' and data['simulated'] is True
    assert data['fields'] == FIELDS
    assert [s['id'] for s in data['scenes']] == NAMES
    for scene in data['scenes']:
        name = scene['id']
        rows = scene['ticks']
        assert [r[0] for r in rows] == list(range(0, 10001, 500))
        for r in rows:
            ms, radar, state, glance, busy, moving, online, touch, csi = r
            assert all(type(v) is int for v in r)
            assert radar in (0, 1, 2) and state in (0, 1, 2)
            assert set(r[3:]) <= {0, 1}
            assert bool(glance) == (name == 'return' and ms == 5000)
            if moving or not online:
                assert state == 0
            if not online:
                assert radar == 0
            if busy or moving or touch or csi:
                assert not glance
        assert rows[6][2] == 1
        assert rows[-1][2] == (1 if name in ('pass','radio') else 2)
        assert [rows[10][i] for i in (4, 6, 7, 8)] == [
            int(name == 'meditate'), int(name != 'outage'), int(name == 'touch'), int(name == 'radio')]
        assert rows[8][5] == int(name == 'rotate')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('generated', nargs='?', type=Path)
    parser.add_argument('--update', action='store_true', help='embed a checked C trace in docs/index.html')
    args = parser.parse_args()
    index = ROOT / 'docs/index.html'
    html = index.read_text(encoding='utf-8')
    assert html.count(MARKER) == 1
    prefix, rest = html.split(MARKER)
    payload, suffix = rest.split('</script>', 1)
    if args.generated:
        generated = json.loads(args.generated.read_bytes())
        check(generated)
        if args.update:
            payload = json.dumps(generated, separators=(',', ':')).replace('<', r'\u003c')
            index.write_text(prefix + MARKER + payload + '</script>' + suffix, encoding='utf-8', newline='\n')
        assert json.loads(payload) == generated, 'viewer is out of date'
    elif args.update:
        parser.error('--update requires the generated JSON path')
    check(json.loads(payload))
    print('PASS desk replay · 7 simulated scenes, 147 ticks, 1 proposal')


if __name__ == '__main__':
    main()
