#!/usr/bin/env python3
"""Run the actual UMAX recorder against a deferred CPU queue, not a Vulkan GPU."""
import pathlib, re, subprocess, sys, tempfile

p = pathlib.Path(sys.argv[1])
if p.is_dir():
    cmd = (p / 'libs/vkd3d/command.c').read_text()
    targets = (p / 'libs/vkd3d/umax02_targets.h').read_text()
else:
    patch = p.read_text()
    cmd = '\n'.join(s[1:] for s in patch.splitlines() if s.startswith('+') and not s.startswith('+++'))
    targets = cmd[cmd.index('static inline unsigned umax02_index'):cmd.index('static inline bool umax02_known')]
blocks=[]
for name in ('umax02_dependency', 'umax02_dispatch'):
    m = re.search(r'^static void ' + name + r'\(.*?^\}', cmd, re.M|re.S)
    if not m:
        raise RuntimeError(f'Cannot find {name}')
    blocks.append(m.group())
harness = pathlib.Path(__file__).with_name('recorder_harness.c').read_text()
with tempfile.TemporaryDirectory() as d:
    main = pathlib.Path(d) / 'probe.c'
    exe = pathlib.Path(d) / 'probe'
    main.write_text(harness.replace('/* INSERT_TARGETS */',targets).replace('/* INSERT_RECORDER */','\n\n'.join(blocks)))
    subprocess.run(['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-unused-variable', str(main), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
