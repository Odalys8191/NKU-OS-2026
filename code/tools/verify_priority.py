#!/usr/bin/env python3
"""2412566: replay priority callbacks, build sched_bench and collect real QEMU serial.
Run inside the existing project container: python3 tools/verify_priority.py
"""
import hashlib
import os
from pathlib import Path
import selectors
import subprocess
import time

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
LOG = ROOT / "report/logs"
LOG.mkdir(parents=True, exist_ok=True)


def run(name, args):
    print("COMMAND:", " ".join(args), flush=True)
    with (LOG / (name + ".log")).open("wb") as out:
        result = subprocess.run(args, stdout=out, stderr=subprocess.STDOUT)
    (LOG / (name + ".exit")).write_text(str(result.returncode) + "\n")
    print(name, "exit=", result.returncode, flush=True)
    return result.returncode


def qemu():
    rc = run("p4-priority-build", ["make", "build-sched_bench", "SCHED=priority"])
    if rc:
        return rc
    args = ["qemu-system-riscv64", "-machine", "virt", "-nographic",
            "-bios", "default", "-kernel", "bin/ucore.img"]
    # Do not modify QEMU arguments or the original workload. Stop shortly after
    # completion; this kernel may still print repeated K> with noninteractive IO.
    proc = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    sel = selectors.DefaultSelector()
    sel.register(proc.stdout, selectors.EVENT_READ)
    raw = bytearray()
    deadline = time.monotonic() + 60
    completed_at = None
    while time.monotonic() < deadline and proc.poll() is None:
        for key, _ in sel.select(.1):
            chunk = os.read(key.fileobj.fileno(), 65536)
            if chunk:
                raw.extend(chunk)
            else:
                sel.unregister(key.fileobj)
        if b"init check memory pass." in raw and completed_at is None:
            completed_at = time.monotonic()
        if completed_at is not None and time.monotonic() - completed_at > .5:
            break
    reason = "completion marker" if completed_at is not None else "timeout/early exit"
    if proc.poll() is None:
        proc.terminate()
    tail, _ = proc.communicate(timeout=5)
    raw.extend(tail)
    sel.close()
    (LOG / "p4-priority-qemu.log").write_bytes(raw)
    (LOG / "p4-priority-qemu.exit").write_text(
        f"qemu_returncode={proc.returncode}\nstop_reason={reason}\n")
    text = raw.decode(errors="replace")
    print(text.split("K>", 1)[0])
    print("Full unfiltered serial saved to", LOG / "p4-priority-qemu.log")
    print("QEMU exit:", proc.returncode, "supervisor:", reason)
    required = ["sched class: priority_scheduler", 'kernel_execve: pid = 2, name = "sched_bench".',
                "sched_bench pass.", "all user-mode processes have quit.", "init check memory pass."]
    ok = all(s in text for s in required)
    (LOG / "p4-priority-check.exit").write_text("0\n" if ok else "1\n")
    return 0 if ok else 1


if __name__ == "__main__":
    inputs = ["Makefile", "CMakeLists.txt", "kern/schedule/sched.c",
              "kern/schedule/default_sched.c", "kern/schedule/sched_priority.c",
              "kern/schedule/default_sched.h", "kern/process/proc.c",
              "tools/test_priority_queue.c", "tools/verify_priority.py", "user/sched_bench.c"]
    (LOG / "p4-priority-sources.sha256").write_text("".join(
        hashlib.sha256(Path(p).read_bytes()).hexdigest() + "  " + p + "\n" for p in inputs))
    Path("build/priority").mkdir(parents=True, exist_ok=True)
    args = ["gcc", "-D__riscv_xlen=64", "-std=gnu99", "-O1", "-g",
            "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-fno-builtin",
            "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    args += ["-I" + d for d in ["libs", "kern/process", "kern/schedule",
                              "kern/trap", "kern/mm", "kern/debug"]]
    args += ["tools/test_priority_queue.c", "-o", "build/priority/test_priority_queue"]
    rc = run("p4-priority-unit-build", args)
    if rc:
        raise SystemExit(rc)
    os.environ["ASAN_OPTIONS"] = "detect_leaks=0"
    rc = run("p4-priority-unit", ["build/priority/test_priority_queue"])
    print((LOG / "p4-priority-unit.log").read_text())
    if rc:
        raise SystemExit(rc)
    raise SystemExit(qemu())
