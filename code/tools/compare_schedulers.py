#!/usr/bin/env python3
"""2412566: run in existing Docker environment; raw logs, CSVs, per-run exits.
Usage: python3 tools/compare_schedulers.py
No external Python dependencies. Re-running refuses to overwrite evidence.
"""
import csv
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import selectors
import statistics
import sys
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
OUT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else ROOT / 'report/logs/p5-benchmark'
OUT.mkdir(parents=True, exist_ok=True)

def command(name, args):
    with (OUT / (name+'.log')).open('wb') as f:
        p = subprocess.run(args, stdout=f, stderr=subprocess.STDOUT)
    (OUT / (name+'.exit')).write_text(str(p.returncode)+'\n')
    assert p.returncode == 0, (name, p.returncode)

def manifest():
    paths = [Path('Makefile'), Path('CMakeLists.txt')]
    for d in ('kern', 'libs', 'user', 'tools'):
        paths += [p for p in Path(d).rglob('*') if p.suffix in ('.c','.h','.S','.ld','.mk','.py','.sh')]
    return {str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}

def boot(name, markers):
    assert not (OUT/(name+'.serial.log.gz')).exists(), 'Refusing to overwrite '+name
    args = ['qemu-system-riscv64','-machine','virt','-nographic','-bios','default','-kernel','bin/ucore.img']
    p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    sel = selectors.DefaultSelector()
    sel.register(p.stdout, selectors.EVENT_READ)
    data = bytearray()
    deadline = time.monotonic()+90
    while p.poll() is None and time.monotonic()<deadline:
        for key,_ in sel.select(.1):
            chunk=os.read(key.fileobj.fileno(),65536)
            if chunk: data.extend(chunk)
            else: sel.unregister(key.fileobj)
        if b'init check memory pass.' in data: break
    reason='completion marker' if b'init check memory pass.' in data else 'timeout/early exit'
    if p.poll() is None: p.terminate()
    tail,_=p.communicate(timeout=5)
    data.extend(tail)
    sel.close()
    with gzip.open(OUT/(name+'.serial.log.gz'),'wb') as f: f.write(data)
    text=data.decode(errors='replace')
    ok=all(m in text for m in markers) and 'panic at' not in text
    meta={'command':args,'qemu_returncode':p.returncode,'stop_reason':reason,'check_exit':0 if ok else 1,
          'kernel_sha256':hashlib.sha256(Path('bin/ucore.img').read_bytes()).hexdigest()}
    (OUT/(name+'.json')).write_text(json.dumps(meta,indent=2)+'\n')
    assert ok, name
    print(name, 'check_exit=0 qemu_returncode='+str(p.returncode), flush=True)
    return text

def write_csv(name,rows):
    with (OUT/name).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=list(rows[0])); w.writeheader(); w.writerows(rows)


def main():
    # Protect the complete evidence set before writing manifests or building.
    if any(OUT.iterdir()):
        raise SystemExit("Refusing to overwrite nonempty evidence directory: " + str(OUT))
    before=manifest()
    (OUT/'sources.sha256').write_text(''.join(v+'  '+k+'\n' for k,v in before.items()))
    command('environment',['bash','-lc','uname -a; cat /etc/os-release; riscv64-unknown-elf-gcc --version; qemu-system-riscv64 --version; git rev-parse HEAD; git status --short --branch'])
    jobs=[]; rounds=[]; competition=[]
    for policy in ('stride','priority'):
        for scenario in range(5):
            command(f'{policy}-s{scenario}-build',['make','-j8','build-sched_bench','SCHED='+policy,'SCHED_STATS=1',f'DEFS=-DBENCH_SCENARIO={scenario}'])
            for r in range(1,4):
                name=f'{policy}-s{scenario}-r{r}'
                text=boot(name,[f'sched class: {policy}_scheduler',f'BENCH scenario={scenario}','sched_bench pass.','init check memory pass.'])
                stats={int(row[0]):list(map(int,row[1:])) for row in re.findall(r'SCHEDSTAT pid=(\d+) arrival=(\d+) first=(\d+) finish=(\d+) cpu=(\d+) wait=(\d+) switches=(\d+)',text)}
                mapping=re.findall(r'BENCH job=(\d+) pid=(\d+) units=(\d+) priority=(\d+)',text)
                assert len(mapping)==4 and len({x[1] for x in mapping})==4
                group=[]
                for job,pid,units,weight in mapping:
                    arrival,first,finish,cpu,wait,switches=stats[int(pid)]
                    row=dict(policy=policy,scenario=scenario,round=r,job=int(job),pid=int(pid),units=int(units),weight=int(weight),arrival=arrival,first=first,finish=finish,cpu=cpu,wait=wait,switches=switches,turnaround=finish-arrival,response=first-arrival,raw=name+'.serial.log.gz')
                    assert arrival<=first<=finish and min(cpu,wait,switches)>=0
                    jobs.append(row);group.append(row)
                span=max(x['finish'] for x in group)-min(x['arrival'] for x in group)
                rounds.append(dict(policy=policy,scenario=scenario,round=r,n_jobs=4,mean_turnaround=statistics.mean(x['turnaround'] for x in group),mean_response=statistics.mean(x['response'] for x in group),mean_wait=statistics.mean(x['wait'] for x in group),throughput=4/span,child_switch_in_total=sum(x['switches'] for x in group),span_ticks=span,raw=name+'.serial.log.gz'))
        command(policy+'-compete-build',['make','-j8','build-sched_compete','SCHED='+policy,'SCHED_STATS=1','DEFS=-DLAB6_COMPETE'])
        for r in range(1,4):
            name=f'{policy}-compete-r{r}'
            text=boot(name,[f'sched class: {policy}_scheduler','sched_compete pass.','init check memory pass.','COMP RECOVERY'])
            samples=re.findall(r'COMP SAMPLE pid=(\d+) weight=(\d+) start=(\d+) end=(\d+) cpu=(\d+) wait=(\d+) switches=(\d+)',text)
            assert len(samples)==3
            total=sum(int(x[4]) for x in samples)
            assert total==600 and len({(x[2],x[3]) for x in samples})==1
            for pid,weight,start,end,cpu,wait,switches in samples:
                competition.append(dict(policy=policy,round=r,pid=int(pid),weight=int(weight),start=int(start),end=int(end),cpu=int(cpu),wait=int(wait),switches=int(switches),share=int(cpu)/total,weight_share=int(weight)/10,difference_pp=100*(int(cpu)/total-int(weight)/10),raw=name+'.serial.log.gz'))
    medians=[]
    for policy in ('stride','priority'):
        for scenario in range(5):
            rows=[x for x in rounds if x['policy']==policy and x['scenario']==scenario]
            row=dict(policy=policy,scenario=scenario,n_rounds=len(rows))
            for key in ('mean_turnaround','mean_response','mean_wait','throughput','child_switch_in_total','span_ticks'):
                row[key]=statistics.median(x[key] for x in rows)
            medians.append(row)
    write_csv('jobs.csv',jobs);write_csv('rounds.csv',rounds);write_csv('medians.csv',medians);write_csv('competition.csv',competition)
    assert before==manifest(), 'Source changed during collection'
    (OUT/'checks.exit').write_text('0\n')
    print('PASS: 30 benchmark boots, 6 competition boots, 120 measured benchmark children; source unchanged.',flush=True)

if __name__=='__main__':main()
