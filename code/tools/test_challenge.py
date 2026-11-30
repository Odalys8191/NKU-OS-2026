from pathlib import Path
import tempfile,shutil,subprocess,json
src=Path(__file__).resolve().parents[1]
work=Path(tempfile.mkdtemp(prefix='lab5-audit-'))
print('AUDIT_DIRECTORY',work,flush=True)
cow=work/'cow'
shutil.copytree(src,cow,ignore=shutil.ignore_patterns('obj','bin','.git','report','__pycache__'))
with (work/'cow-build.log').open('w') as out:
 r=subprocess.run(['make','-j4','build-cowtest','DEFS+=-DLAB5_COW_CHECK'],cwd=cow,stdout=out,stderr=subprocess.STDOUT,timeout=120)
print('COW_BUILD_EXIT',r.returncode,flush=True)
if r.returncode==0:
 with (work/'cow-qemu.log').open('w') as out:
  p=subprocess.Popen(['qemu-system-riscv64','-machine','virt','-nographic','-bios','default','-kernel','bin/ucore.img'],cwd=cow,stdin=subprocess.PIPE,stdout=out,stderr=subprocess.STDOUT)
  import time
  for i in range(100):
   time.sleep(.1)
   s=(work/'cow-qemu.log').read_text()
   if 'init check memory pass.' in s or 'kernel panic' in s:break
  p.terminate();p.wait(timeout=5)
 markers = ['DIRTY MODEL vulnerable shared-page corruption reproduced', 'DIRTY MODEL fixed isolation PASS', 'COW kernel checks PASS', 'COW user multigeneration isolation readonly wait-copyout PASS', 'init check memory pass.']
 passed = all(m in s for m in markers) and 'kernel panic' not in s and 'user panic' not in s
 print('PASS' if passed else 'FAIL', flush=True)
 logs = src.parent / 'report/logs/challenge'
 logs.mkdir(parents=True, exist_ok=True)
 for name in ('cow-build.log', 'cow-qemu.log'): shutil.copy2(work/name, logs/name)
 (logs/'result.json').write_text(json.dumps({'passed':passed,'temporary_tree':str(work),'scope':'COW kernel checks, real user fork, deterministic alias-write model'},indent=2))
 if not passed: raise SystemExit(1)
print('DONE',work,flush=True)




if r.returncode != 0: raise SystemExit(r.returncode)
