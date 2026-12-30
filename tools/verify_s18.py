#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check the S18 evidence and optionally the downloaded ZIP without extracting it."""
import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]
GUIDE = ROOT / 'docs/hardware/s18'
FIT = ROOT / 'docs/evidence/s18-fit.json'
ARCHIVE = 'DeskBot-S18-LD2402L.zip'


def check_stream(stream, record, name):
    sha = hashlib.sha256()
    size = 0
    for chunk in iter(lambda: stream.read(1024 * 1024), b''):
        size += len(chunk)
        sha.update(chunk)
    if size != record['bytes'] or sha.hexdigest() != record['sha256']:
        raise ValueError(f'Size or SHA-256 mismatch for {name}')


def verify_records(manifest):
    assert manifest['schema'] == 'deskbot.s18.release/v1'
    assert manifest['stage'] == 'digital-fit-and-slicer' and manifest['measured_hardware'] is False
    fit = json.loads(FIT.read_text(encoding='utf-8'))
    assert manifest['inputs']['s17_blend_sha256'] == fit['基准 SHA256']
    assert fit['几何']['S17Base'] == fit['几何']['S18Base']
    steps = fit['装入与旋转采样']
    for step, poses in [('magnet0', 154), ('magnet1', 154), ('radar', 179),
                        ('mainboard', 190), ('lid', 137)]:
        assert steps[step]['n'] == poses and steps[step]['collisions'] == 0, step
    assert (steps['old_path']['n'], steps['old_path']['collisions']) == (137, 75)
    assert steps['harness'] == {'poses': 99, 'issues': {}}
    assert set(steps['rotation']) == {'internal_11', 'internal_12', 'internal_15'}
    for sample in steps['rotation'].values():
        assert sample['samples'] == 72 and sample['newParts'] == sample['changed'] == 0
        assert sample['newMax'] == sample['oldMax']

    members = manifest['package_members']
    for name, path in [('01-内核布局.png', GUIDE / 'layout.png'), ('02-三线接法.png', GUIDE / 'wiring.png'),
                       ('03-内壁与装配.png', GUIDE / 'assembly.png'), ('04-打印与试配.png', GUIDE / 'print.png'),
                       ('S18-核验记录.json', FIT), ('NOTICE.md', GUIDE / 'NOTICE.md'),
                       ('LICENSE', ROOT / 'LICENSE'), ('LICENSES/Apache-2.0.txt', ROOT / 'LICENSES/Apache-2.0.txt')]:
        with path.open('rb') as stream:
            check_stream(stream, members[name], path)
    copies = {'DeskBot-S18-LD2402L.blend': 'DeskBot-S18-LD2402L.blend', 'S18-assembly.mp4': 'S18-装配演示.mp4'}
    copies.update({name: '试装件/' + name for name in fit['试切片']})
    assert set(manifest['assets']) == set(copies) | {ARCHIVE}
    for asset, member in copies.items():
        assert manifest['assets'][asset] == members[member], asset
    print('PASS S18 digital fit record, illustrations, notices and release manifest')


def verify_download(path, manifest):
    with path.open('rb') as stream:
        check_stream(stream, manifest['assets'][ARCHIVE], path)
    members = manifest['package_members']
    with ZipFile(path) as archive:
        if sorted(archive.namelist()) != sorted('DeskBot-S18/' + name for name in members):
            raise ValueError('Unexpected ZIP contents')
        for name, record in members.items():
            with archive.open('DeskBot-S18/' + name) as stream:
                check_stream(stream, record, name)
    print(f'PASS S18 ZIP and all {len(members)} member hashes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('zip', nargs='?', type=Path, help='path to ' + ARCHIVE)
    args = parser.parse_args()
    release = json.loads((GUIDE / 'release.json').read_text(encoding='utf-8'))
    verify_records(release)
    if args.zip:
        verify_download(args.zip, release)
