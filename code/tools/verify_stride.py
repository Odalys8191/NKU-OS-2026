#!/usr/bin/env python3
"""P3 evidence runner. Run inside the existing project amd64 container.

Usage: python3 tools/verify_stride.py {grade|boundaries|priority}
Uses the unchanged course grader and priority workload; no package installation.
"""
import hashlib
import os
from pathlib import Path
import selectors
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
os.chdir(ROOT)
LOG = ROOT / "report/logs"
LOG.mkdir(parents=True, exist_ok=True)


def run(name, args):
    with (LOG / (name + ".log")).open("wb") as out:
        result = subprocess.run(args, stdout=out, stderr=subprocess.STDOUT)
    (LOG / (name + ".exit")).write_text(str(result.returncode) + "\n")
    print(name, "exit=", result.returncode, flush=True)
    return result.returncode


def grade():
    # Preserve the longest raw serial snapshot before make removes GRADE_TMP.
    with (LOG / "p3-grade.log").open("wb") as out:
        proc = subprocess.Popen(["make", "grade"], stdout=out, stderr=subprocess.STDOUT)
        best = b""
        while proc.poll() is None:
            try:
                data = Path("/tmp/lab6_grade/.qemu.out").read_bytes()
                if len(data) > len(best):
                    best = data
            except FileNotFoundError:
                pass
            time.sleep(.05)
    (LOG / "p3-grade-serial.log").write_bytes(best)
    (LOG / "p3-grade.exit").write_text(str(proc.returncode) + "\n")
    print((LOG / "p3-grade.log").read_text())
    return proc.returncode


def boundaries():
    Path("build/stride-queue").mkdir(parents=True, exist_ok=True)
    args = ["gcc", "-D__riscv_xlen=64", "-std=gnu99", "-O1", "-g",
            "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-fno-builtin",
            "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
    args += ["-I" + d for d in ["libs", "kern/process", "kern/schedule",
                              "kern/trap", "kern/mm", "kern/debug"]]
    args += ["tools/test_stride_queue.c", "-o", "build/stride-queue/test_stride_queue"]
    rc = run("p3-boundaries-build", args)
    if rc:
        return rc
    os.environ["ASAN_OPTIONS"] = "detect_leaks=0"
    rc = run("p3-boundaries", ["build/stride-queue/test_stride_queue"])
    print((LOG / "p3-boundaries.log").read_text())
    return rc


def priority():
    rc = run("p3-priority-build", ["make", "build-priority", "SCHED=stride"])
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
    (LOG / "p3-priority-qemu.log").write_bytes(raw)
    (LOG / "p3-priority-qemu.exit").write_text(
        f"qemu_returncode={proc.returncode}\nstop_reason={reason}\n")
    text = raw.decode(errors="replace")
    print(text.split("K>", 1)[0])
    print("Full unfiltered serial saved to", LOG / "p3-priority-qemu.log")
    print("QEMU exit:", proc.returncode, "supervisor:", reason)
    required = ["sched class: stride_scheduler", 'kernel_execve: pid = 2, name = "priority".',
                "sched result:", "all user-mode processes have quit.", "init check memory pass."]
    ok = all(s in text for s in required) and text.count("child pid ") == 5
    (LOG / "p3-priority-check.exit").write_text("0\n" if ok else "1\n")
    return 0 if ok else 1


if __name__ == "__main__":
    actions = {"grade": grade, "boundaries": boundaries, "priority": priority}
    if len(sys.argv) != 2 or sys.argv[1] not in actions:
        raise SystemExit(__doc__)
    inputs = ["Makefile", "kern/schedule/sched.c", "kern/schedule/default_sched.c",
              "kern/schedule/default_sched_stride.c", "libs/skew_heap.h",
              "tools/inject.py", "tools/test_lab6.c", "tools/grade.sh",
              "tools/test_stride_queue.c", "tools/verify_stride.py", "user/priority.c"]
    (LOG / ("p3-" + sys.argv[1] + "-sources.sha256")).write_text("".join(
        hashlib.sha256(Path(p).read_bytes()).hexdigest() + "  " + p + "\n" for p in inputs))
    raise SystemExit(actions[sys.argv[1]]())
