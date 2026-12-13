#!/usr/bin/env python3
"""Check WRAP01 on the prepared source tree; compile the actual functions against test doubles."""
import os
from pathlib import Path
import subprocess as sp
import tempfile

here = Path(__file__).resolve().parent
project = here.parents[1]
upstream = project / 'upstream'
src = upstream / 'libs/vkd3d'

def extract(text, anchor):
    start = text.index(anchor)
    return text[start:text.index('\n}\n', start)+3]

def git(*args):
    return sp.check_output(['git', '-C', upstream, *args])

with tempfile.TemporaryDirectory(prefix='cull01-') as work:
    root = Path(work)
    # An isolated index checks both patch chains and byte-for-byte reverse restoration.
    os.environ['GIT_INDEX_FILE'] = str(root/'index')
    git('read-tree', '91320c71a02fcd8852d427c73c8e7cd2351cdb14')
    git('apply', '--cached', project/'umax021/full-from-91320c71.patch')
    git('apply', '--cached', project/'cull01/CULL01.patch')
    git('apply', '--cached', project/'cull011/CULL01.1.patch')
    git('apply', '--cached', project/'cull02/CULL02.patch')
    baseline = git('write-tree')
    patch = project/'wrap01/WRAP01.patch'
    git('apply', '--cached', patch)
    full = git('write-tree')
    git('diff', '--exit-code', '--quiet')
    git('apply', '--cached', '-R', patch)
    assert git('write-tree') == baseline
    git('read-tree', '91320c71a02fcd8852d427c73c8e7cd2351cdb14')
    git('apply', '--cached', project/'wrap01/full-from-91320c71.patch')
    assert git('write-tree') == full
    print('Incremental and full patch trees match; reverse restores the complete baseline.')

    c = (src/'command.c').read_text()
    d = (src/'device.c').read_text()
    start = c.index('        static unsigned int warned;', c.index('static void STDMETHODCALLTYPE d3d12_command_list_Dispatch('))
    gate = c[start:c.index('        if (nx_enabled())',start)]
    # Guard both the plain and generated-command paths, before predication scratch.
    begin = c.index('static void STDMETHODCALLTYPE d3d12_command_list_ExecuteIndirect(')
    hook = c.index('    if (cull011_skip_indirect(list, sig_impl))', begin)
    assert hook < c.index('    if (sig_impl->requires_state_template)', begin)
    assert hook < c.index('d3d12_command_list_emit_predicated_command(', begin)
    # On otherwise identical interface inputs, compute the expected FD725 cache key.
    fnv = (upstream/'include/private/hashmap.h').read_text()
    start_key = d.index('        device->cull01_batch = cull01_worker_batch(device);')
    update_key = d[start_key:d.index('        if (gs01_first(&seen))',start_key)]
    # Reuse the previous recorder/retirement matrix with a new policy bit.
    compiled = (project/'cull02/tests/smoke.c').read_text()
    compiled = compiled.replace('bool cull01_skip_shadow, cull02_local;',
                                'bool cull01_skip_shadow, cull02_local, wrap01_strict;')
    compiled = compiled.replace('static const char *batch_env,', 'static const char *wrap_env, *batch_env,')
    compiled = compiled.replace('const char *val = ', 'const char *val = !strcmp(key,"VKD3D_RE9_STRICT_MESHLET") ? wrap_env : ')
    compiled = compiled.replace('    batch_env = "local8";', (here/'wrap-matrix.inc').read_text())
    compiled = compiled.replace('    batch_env = "guard8";', '    wrap_env = "1";\n    batch_env = "guard8";')
    compiled = compiled.replace('assert(select_key(&dev)==(ok ? active : baseline));',
                                'assert(select_key(&dev)==(ok ? active : baseline) && !dev.wrap01_strict);')
    assert '0xe546173efe444a3e' in compiled
    compiled = compiled.replace('CULL02 selector/', 'WRAP01 selector/')
    for marker, block in {
        'RECORDER': extract(c, 'static void cull01_dispatch_workers('),
        'SELECTOR': extract(d, 'static bool cull011_option(') + extract(d, 'static const char *cull011_skip_value(')
                    + extract(d, 'static unsigned int cull01_worker_batch('),
        'INDIRECT': extract(c, 'static bool cull011_skip_indirect('),
        'HASH': ''.join(extract(fnv,'static inline uint64_t hash_fnv1_iterate_'+kind+'(')
                        for kind in ('u8', 'u32', 'string')),
        'KEY': update_key,
        'RETIRE': extract(c, 'static void cull01_note_retirement('),
        'GATE': gate
    }.items():
        compiled = compiled.replace('/* @'+marker+'@ */', block)
    (root/'smoke.c').write_text(compiled)
    for env in ['POSIX', 'WIN32']:
        sp.run([os.environ.get('CC','cc'),'-Werror','-Wall','-Wextra','-std=c11','-O2','-DTEST_'+env,
                'smoke.c','-o','smoke'],cwd=root,check=True)
        sp.run([root/'smoke'],cwd=root,check=True)
