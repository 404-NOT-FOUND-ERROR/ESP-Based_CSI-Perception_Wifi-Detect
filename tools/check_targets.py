#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile the portable C cores with Espressif GCC. No flashing or target hardware."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FLAGS = ['-std=c11', '-Os', '-Wall', '-Wextra', '-Werror', '-fstack-usage']
COMPONENTS = {
    's3': {'desk_csi_s3': 'desk_csi_s3_t', 'desk_presence': 'desk_presence_t',
           'desk_radar': 'desk_radar_rx_t'},
    'rv32': {'desk_radar': 'desk_radar_tx_t'},
}


def run(work, *command):
    env = dict(os.environ, TEMP=str(work), TMP=str(work), TMPDIR=str(work), LC_ALL='C')
    return subprocess.check_output(command, cwd=work, env=env, text=True, encoding='utf-8',
                                   errors='replace').strip()


def measure(work, cc, flags, name, state):
    folder = ROOT / 'components' / name
    source = folder / (name + '.c')
    header = folder / 'include' / (name + '.h')
    obj = work / (name + '.o')
    suffix = '.exe' if cc.name.endswith('.exe') else ''
    prefix = cc.name[:-len('gcc' + suffix)]
    size = cc.with_name(prefix + 'size' + suffix)
    nm = cc.with_name(prefix + 'nm' + suffix)
    build = [cc, *flags, '-I', header.parent, '-c']
    run(work, *build, source, '-o', obj)
    fields = run(work, size, '-B', obj).splitlines()[-1].split()
    text, data, bss = map(int, fields[:3])

    stack = {}
    for line in obj.with_suffix('.su').read_text(encoding='utf-8').splitlines():
        location, amount, kind = line.rsplit('\t', 2)
        if kind != 'static':
            raise ValueError(f'Non-static frame: {line}')
        stack[location.rsplit(':', 1)[-1]] = int(amount)
    peak = max(stack.values())

    # The firmware owns these structures. Obtain target sizeof from a separate symbol.
    probe = work / 'state_size.c'
    probe.write_text(f'#include "{name}.h"\nunsigned char state_bytes[sizeof({state})];\n',
                     encoding='utf-8')
    run(work, *build, probe, '-o', 'state_size.o')
    symbols = run(work, nm, '-S', '--defined-only', 'state_size.o')
    state_bytes, = [int(line.split()[1], 16) for line in symbols.splitlines()
                    if line.split()[-1:] == ['state_bytes']]
    return dict(component=name, text=text, data=data, bss=bss, state_type=state,
                state_bytes=state_bytes, max_static_frame=peak,
                max_functions=sorted(k for k in stack if stack[k] == peak),
                source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                header_sha256=hashlib.sha256(header.read_bytes()).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--target', choices=['all', *COMPONENTS], default='all')
    parser.add_argument('--s3-cc', default='xtensa-esp32s3-elf-gcc')
    parser.add_argument('--rv32-cc', default='riscv32-esp-elf-gcc')
    args = parser.parse_args()
    output = ROOT / '.build' / 'targets'
    output.mkdir(parents=True, exist_ok=True)
    for target, modules in COMPONENTS.items():
        if args.target not in ('all', target):
            continue
        executable = shutil.which(getattr(args, target + '_cc'))
        if not executable:
            parser.error(f'Provide --{target}-cc or add its GCC toolchain to PATH')
        cc = Path(executable).absolute()
        flags = FLAGS + (['-march=rv32imac_zicsr_zifencei', '-mabi=ilp32'] if target == 'rv32' else [])
        with tempfile.TemporaryDirectory(dir=output) as directory:
            work = Path(directory)
            version = run(work, cc, '--version').splitlines()[0]
            print(version)
            rows = [measure(work, cc, flags, name, state) for name, state in modules.items()]
            for row in rows:
                print('{component} text={text} data={data} bss={bss} {state_type}={state_bytes} '
                      'max_static_frame={max_static_frame} {max_functions}'.format(**row))
            report = dict(target=target, compiler=version, flags=flags, units='bytes', objects=rows)
            (output / (target + '.json')).write_text(json.dumps(report, indent=2) + '\n',
                                                    encoding='utf-8')


if __name__ == '__main__':
    main()
