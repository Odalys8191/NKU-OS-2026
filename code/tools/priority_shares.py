#!/usr/bin/env python3
"""Parse unchanged user/priority.c output: parent wait order is weight order 1..5.

Usage: python3 tools/priority_shares.py report/logs/p3-priority-qemu.log
Writes CSV to stdout; child times are finish observations, parent times are waits.
"""
import csv
from pathlib import Path
import re
import sys

text = Path(sys.argv[1]).read_text()
children = {int(pid): (int(acc), int(end)) for pid, acc, end in re.findall(
    r"child pid (\d+), acc (\d+), time (\d+)", text)}
parents = [tuple(map(int, row)) for row in re.findall(
    r"main: pid (\d+), acc (\d+), time (\d+)", text)]
assert len(children) == len(parents) == 5
assert len({p[0] for p in parents}) == 5
assert "sched class: stride_scheduler" in text
assert "init check memory pass." in text
total = sum(row[1] for row in parents)
assert total > 0
results = [int(n) for n in re.search(r"sched result:([^\r\n]+)", text)[1].split()]
assert results == [(acc * 2 // parents[0][1] + 1) // 2 for _, acc, _ in parents]
writer = csv.writer(sys.stdout)
writer.writerow(["weight", "pid", "acc", "child_end_ms", "parent_wait_ms",
                 "acc_total", "share", "target", "difference_pp", "sched_result"])
for weight, (pid, acc, wait) in enumerate(parents, 1):
    assert children[pid][0] == acc
    share, target = acc / total, weight / 15
    writer.writerow([weight, pid, acc, children[pid][1], wait, total,
                     f"{share:.9f}", f"{target:.9f}",
                     f"{(share-target)*100:+.6f}", results[weight-1]])
