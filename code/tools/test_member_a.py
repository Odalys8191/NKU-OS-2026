#!/usr/bin/env python3
"""2412266: actual RV64/QEMU checks in an isolated build, not full make grade."""
import hashlib
import json
from pathlib import Path
import re
import selectors
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT / "report/logs"
LOGS.mkdir(parents=True, exist_ok=True)
WORK = Path(tempfile.mkdtemp(prefix="lab6-member-a-"))
TREE = WORK / "project"


def hashes():
    paths = [ROOT / "Makefile"]
    for folder in ("kern", "libs", "user", "tools"):
        paths.extend(p for p in (ROOT / folder).rglob("*") if p.is_file())
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(paths) if "__pycache__" not in p.parts}


def command(args, name, timeout=180):
    with (LOGS / name).open("w") as out:
        out.write("COMMAND: " + " ".join(args) + "\n")
        out.flush()
        result = subprocess.run(args, cwd=TREE, stdout=out, stderr=subprocess.STDOUT,
                                timeout=timeout)
        out.write("\nEXIT_CODE: %d\n" % result.returncode)
    if result.returncode:
        raise RuntimeError(name + "\n" + (LOGS / name).read_text()[-5000:])


def boot(name, markers, timeout=30, expected_panic=False):
    args = ["qemu-system-riscv64", "-machine", "virt", "-m", "128M", "-smp", "1",
            "-nographic", "-bios", "default", "-kernel", "bin/ucore.img"]
    process = subprocess.Popen(args, cwd=TREE, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
    data = bytearray()
    deadline = time.monotonic() + timeout
    selector = selectors.DefaultSelector()
    selector.register(process.stdout, selectors.EVENT_READ)
    try:
        while time.monotonic() < deadline:
            if selector.select(0.1):
                chunk = process.stdout.read1(65536)
                if not chunk:
                    break
                data.extend(chunk)
                text = data.decode(errors="replace")
                if all(m in text for m in markers):
                    break
            elif process.poll() is not None:
                break
    finally:
        process.terminate()
        try:
            tail = process.communicate(timeout=3)[0]
        except subprocess.TimeoutExpired:
            process.kill()
            tail = process.communicate()[0]
        data.extend(tail)
        selector.close()
    text = data.decode(errors="replace")
    (LOGS / name).write_text("COMMAND: " + " ".join(args) + "\n" + text +
                            "\nRunner stopped QEMU after markers/panic/deadline.\n")
    assert all(m in text for m in markers), name + ": expected markers missing\n" + text[-2500:]
    assert expected_panic or "kernel panic" not in text, name + ": unexpected kernel panic"
    assert "user panic" not in text, name + ": user assertion failed"
    print("PASS", name, flush=True)
    return text


def build(program, name, extra="", stats=False):
    definitions = ("-DTEST=" + program + " -DTESTSTART=_binary_obj___user_" + program +
                   "_out_start -DTESTSIZE=_binary_obj___user_" + program + "_out_size " + extra)
    command(["make", "-j4", "SCHED=fifo", "SCHED_STATS=" + str(int(stats)),
             "DEFS=" + definitions], name)


snapshot = hashes()
results = {"scope": "member A only; RR/Stride not implemented", "temporary_tree": str(TREE),
           "passed": False, "checks": [], "benchmarks": []}
print("Temporary tree:", TREE, flush=True)
shutil.copytree(ROOT, TREE, ignore=shutil.ignore_patterns("obj", "bin", ".git", "report",
                                                       "__pycache__"))
with (LOGS / "environment.log").open("w") as out:
    for args in (["uname", "-a"], ["riscv64-unknown-elf-gcc", "--version"],
                 ["qemu-system-riscv64", "--version"], ["make", "--version"],
                 ["python3", "--version"]):
        subprocess.run(args, stdout=out, stderr=subprocess.STDOUT, check=True)

try:
    procfile = TREE / "kern/process/proc.c"
    original = procfile.read_text()
    injected = "static void member_a_boot_checks(void);\nstatic void member_a_thread_checks(void);\n" + original
    anchor = "assert(initproc->pid == 1 && initproc->parent == idleproc);"
    assert injected.count(anchor) == 1
    injected = injected.replace(anchor, anchor + "\n    member_a_boot_checks();")
    anchor = "    // 在创建用户进程前记录基线，回收所有后代后核对。"
    assert injected.count(anchor) == 1
    injected = injected.replace(anchor, "    member_a_thread_checks();\n" + anchor)
    injected += '\n#include "../../tools/member_a_checks.inc"\n'
    procfile.write_text(injected)
    build("exit", "checks-build.log")
    markers = ["[A] PCB initialization PASS", "[A] FIFO order removal requeue empty and nonpreemption PASS",
               "[A] timer null current policy dispatch and idle reschedule PASS",
               "[A] empty run queue selects idle PASS",
               "[A] real context switches FIFO yield and wait PASS",
               "[A] blocked wakeup exit and page reclamation PASS",
               "[A] sole runnable process repeated scheduling PASS", "init check memory pass."]
    boot("checks-qemu.log", markers)
    results["checks"].extend(markers)

    for macro, message in [("A_NEGATIVE_DUPLICATE", "proc->rq == NULL && list_empty"),
                           ("A_NEGATIVE_WRONG_QUEUE", "proc->rq == rq && !list_empty")]:
        build("exit", macro + "-build.log", "-D" + macro)
        boot(macro + "-qemu.log", ["kernel panic", message], expected_panic=True)
        results["checks"].append(macro + " correctly rejected")

    # The rest uses unmodified production proc.c; no mock scheduling class.
    procfile.write_text(original)
    programs = ["hello", "exit", "yield", "forktest", "forktree", "testbss",
                "badarg", "faultread", "faultreadkernel", "fifo_test"]
    for program in programs:
        build(program, program + "-build.log")
        text = boot(program + "-qemu.log", ["sched class: FIFO_scheduler", "init check memory pass."])
        if program in ("exit", "yield", "forktest", "fifo_test"):
            assert program + " pass." in text
        if program == "fifo_test":
            events = re.findall(r"FIFO (start|end|yield|resume) ([0-2])", text)
            expected = [(event, str(i)) for i in range(3) for event in ("start", "end")]
            expected += [(event, str(i)) for event in ("yield", "resume") for i in range(3)]
            assert events == expected, events
        results["checks"].append(program + " lifecycle and memory reclamation")

    for scenario in range(4):
        build("sched_bench", "bench-%d-build.log" % scenario,
              "-DBENCH_SCENARIO=%d" % scenario, stats=True)
        for repeat in range(3):
            name = "bench-%d-%d-qemu.log" % (scenario, repeat + 1)
            text = boot(name, ["sched_bench pass.", "init check memory pass."])
            jobs = {int(pid): {"job": int(job), "units": int(units), "priority": int(priority)}
                    for job, pid, units, priority in re.findall(
                        r"BENCH job=(\d+) pid=(\d+) units=(\d+) priority=(\d+)", text)}
            rows = []
            for values in re.findall(r"SCHEDSTAT pid=(\d+) arrival=(\d+) first=(\d+) finish=(\d+) cpu=(\d+) wait=(\d+) switches=(\d+)", text):
                pid, arrival, first, finish, cpu, wait, switches = map(int, values)
                if pid in jobs:
                    rows.append(dict(jobs[pid], pid=pid, arrival=arrival, first=first,
                                     finish=finish, cpu=cpu, wait=wait, switches=switches))
            assert len(rows) == 4 and all(r["switches"] == 1 for r in rows)
            span = max(r["finish"] for r in rows) - min(r["arrival"] for r in rows)
            assert span > 0
            metrics = {"turnaround_ms": sum(r["finish"] - r["arrival"] for r in rows) * 10 / 4,
                       "wait_ms": sum(r["wait"] for r in rows) * 10 / 4,
                       "response_ms": sum(r["first"] - r["arrival"] for r in rows) * 10 / 4,
                       "throughput_per_s": 4 / (span * .01),
                       "worker_switches": sum(r["switches"] for r in rows)}
            results["benchmarks"].append(dict(scenario=scenario, repeat=repeat + 1,
                                               rows=rows, metrics=metrics))

    results["passed"] = True
finally:
    results["sources_unchanged"] = snapshot == hashes()
    results["source_sha256"] = snapshot
    results["passed"] = results["passed"] and results["sources_unchanged"]
    (LOGS / "member-a-result.json").write_text(json.dumps(results, ensure_ascii=False, indent=2) + "\n")
print("ALL MEMBER A TESTS PASS" if results["passed"] else "FAIL", flush=True)
raise SystemExit(0 if results["passed"] else 1)
