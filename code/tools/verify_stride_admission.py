#!/usr/bin/env python3
"""2412566: isolated old/fixed sources, unit oracle, grade, real RV64, 36 boots.
Run in the existing project container: python3 tools/verify_stride_admission.py
Refuses to overwrite evidence; no dependencies beyond the existing environment.
"""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'report/logs/stride-admission-2026-12-11'
COPY = ROOT.parent / '.artifacts/stride-admission-2026-12-11'


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
    m.LOG = OUT
    return m


def command(name, args, expected=0):
    with (OUT/(name+'.log')).open('wb') as f:
        p = subprocess.run(args, stdout=f, stderr=subprocess.STDOUT)
    (OUT/(name+'.json')).write_text(json.dumps(dict(command=args, cwd=os.getcwd(),
        exit=p.returncode, expected_exit=expected), indent=2)+'\n')
    print(name, 'exit='+str(p.returncode), flush=True)
    assert p.returncode == expected, name


def main():
    if OUT.exists() or COPY.exists():
        raise SystemExit('Refusing to overwrite evidence or snapshots')
    OUT.mkdir(parents=True); COPY.mkdir(parents=True)
    fixed = COPY/'fixed/code'
    shutil.copytree(ROOT, fixed, ignore=shutil.ignore_patterns(
        'bin','obj','build','report','__pycache__'))
    os.chdir(ROOT.parent)
    command('baseline', ['git','show','--no-patch','--format=fuller','cc307f5'])
    command('working-version', ['git','diff','--binary','cc307f5','--','code'])
    with (COPY/'baseline.tar').open('wb') as f:
        subprocess.run(['git','archive','cc307f5','code'], stdout=f, check=True)
    old = COPY/'old'
    old.mkdir()
    with tarfile.open(COPY/'baseline.tar') as t: t.extractall(old)
    old = old/'code'
    shutil.copyfile(fixed/'tools/test_stride_admission.c', old/'tools/test_stride_admission.c')
    for name, root in [('old',old),('fixed',fixed)]:
        paths = [p for p in root.rglob('*') if p.is_file()]
        (OUT/(name+'-sources.sha256')).write_text(''.join(
            hashlib.sha256(p.read_bytes()).hexdigest()+'  '+str(p.relative_to(root))+'\n'
            for p in sorted(paths)))
        os.chdir(root); Path('build').mkdir()
        flags = ['gcc','-D__riscv_xlen=64','-std=gnu99','-O1','-g','-Wall',
                 '-Wextra','-Werror','-Wno-unused-parameter','-fno-builtin',
                 '-fsanitize=address,undefined','-fno-omit-frame-pointer']
        flags += ['-I'+d for d in ['libs','kern/process','kern/schedule','kern/trap',
                                  'kern/mm','kern/debug','kern/sync','kern/driver']]
        if name == 'old': flags += ['-DADMISSION_OLD']
        command(name+'-oracle-build', flags+['tools/test_stride_admission.c','-o','build/admission'])
        os.environ['ASAN_OPTIONS'] = 'detect_leaks=0'
        command(name+'-oracle', ['build/admission'], expected=1 if name=='old' else 0)
    os.chdir(fixed)
    command('environment', ['bash','-lc',
        'uname -a; cat /etc/os-release; riscv64-unknown-elf-gcc --version; qemu-system-riscv64 --version'])
    s = load('stride', fixed/'tools/verify_stride.py')
    for name, fn in [('boundaries',s.boundaries),('grade',s.grade)]:
        rc = fn(); (OUT/(name+'.exit')).write_text(str(rc)+'\n')
        assert rc == 0, name
    flags = ['gcc','-D__riscv_xlen=64','-std=gnu99','-O1','-g','-Wall','-Wextra',
             '-Werror','-Wno-unused-parameter','-fno-builtin','-fsanitize=address,undefined',
             '-fno-omit-frame-pointer']
    flags += ['-I'+d for d in ['libs','kern/process','kern/schedule','kern/trap','kern/mm','kern/debug']]
    command('priority-unit-build', flags+['tools/test_priority_queue.c','-o','build/priority-unit'])
    command('priority-unit', ['build/priority-unit'])
    command('admission-qemu-build', ['make','-j8','build-stride_admission','SCHED=stride',
                                    'DEFS=-DLAB6_STRIDE_ADMISSION_TRACE'])
    b = load('bench', fixed/'tools/compare_schedulers.py'); b.OUT = OUT
    text = b.boot('admission-qemu', ['sched class: stride_scheduler','stride_admission pass.',
        'all user-mode processes have quit.','init check memory pass.'])
    events = re.findall(r'STRIDE ADMIT pid=(\d+) reason=(first|wake) old=(\d+) V=(\d+) key=(\d+)',text)
    assert events and all(v == k for _,_,_,v,k in events)
    waits = re.findall(r'ADMISSION WAIT round=(\d+) parent=(\d+) child=(\d+)',text)
    assert len(waits) == 3
    for r, parent, child in waits:
        assert any(pid==child and reason=='first' and old!=v for pid,reason,old,v,k in events)
        start = text.index('ADMISSION WAIT round='+r)
        end = text.index('ADMISSION REAP round='+r)
        assert re.search(r'STRIDE ADMIT pid='+parent+r' reason=wake old=\d+ V=\d+ key=\d+',text[start:end])
    assert any(reason=='wake' and old!=v for pid,reason,old,v,k in events)
    (OUT/'admission-observations.json').write_text(json.dumps(dict(check_exit=0,
        events=events, waits=waits, rule='every observed admission key equals V; each fork and wait has an event'),indent=2)+'\n')
    command('benchmark', ['python3','tools/compare_schedulers.py',str(OUT/'benchmark')])
    (OUT/'checks.exit').write_text('0\n')
    print('PASS old failure, fixed oracle, boundaries, original grade, priority unit, real admission, 36 benchmark boots',flush=True)


if __name__ == '__main__': main()
