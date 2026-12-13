#!/usr/bin/env python3
"""Check CULL01 on the prepared source tree; compile the actual functions against test doubles."""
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
    baseline = git('write-tree')
    patch = project/'cull01/CULL01.patch'
    git('apply', '--cached', patch)
    full = git('write-tree')
    git('diff', '--exit-code', '--quiet')
    git('apply', '--cached', '-R', patch)
    assert git('write-tree') == baseline
    git('read-tree', '91320c71a02fcd8852d427c73c8e7cd2351cdb14')
    git('apply', '--cached', project/'cull01/full-from-91320c71.patch')
    assert git('write-tree') == full
    print('Incremental and full patch trees match; reverse restores the complete baseline.')

    c = (src/'command.c').read_text()
    d = (src/'device.c').read_text()
    start = c.index('        static unsigned int warned;', c.index('static void STDMETHODCALLTYPE d3d12_command_list_Dispatch('))
    gate = c[start:c.index('        if (nx_enabled())',start)]
    compiled = (here/'smoke.c').read_text()
    for marker, block in {
        'RECORDER': extract(c, 'static void cull01_dispatch_workers('),
        'SELECTOR': extract(d, 'static unsigned int cull01_worker_batch('),
        'RETIRE': extract(c, 'static void cull01_note_retirement('),
        'GATE': gate
    }.items():
        compiled = compiled.replace('/* @'+marker+'@ */', block)
    (root/'smoke.c').write_text(compiled)
    sp.run([os.environ.get('CC','cc'),'-Werror','-Wall','-Wextra','-std=c11','-O2','smoke.c','-o','smoke'],cwd=root,check=True)
    sp.run([root/'smoke'],cwd=root,check=True)
