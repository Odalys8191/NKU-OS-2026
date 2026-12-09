// lab6 Challenge 1 2412266: deterministic CPU work, reusable by every policy.
#include <ulib.h>
#include <stdio.h>

#ifndef BENCH_SCENARIO
#define BENCH_SCENARIO 0
#endif

static void cpu_work(unsigned units)
{
    volatile unsigned value = 1;
    for (unsigned u = 0; u < units; u++)
        for (unsigned i = 0; i < 2000000; i++)
            value = value * 1664525u + 1013904223u;
}

int main(void)
{
    const unsigned mixed[] = {12, 2, 4, 1};
    int pids[4], status;
    cprintf("BENCH scenario=%d\n", BENCH_SCENARIO);
    for (int i = 0; i < 4; i++) {
        unsigned units = (BENCH_SCENARIO == 1 || BENCH_SCENARIO == 4) ? mixed[i] : 4;
        pids[i] = fork();
        assert(pids[i] >= 0);
        if (pids[i] == 0) {
            lab6_setpriority(BENCH_SCENARIO == 3 ? i + 1 : 1);
            cprintf("BENCH job=%d pid=%d units=%u priority=%d\n",
                    i, getpid(), units, BENCH_SCENARIO == 3 ? i + 1 : 1);
            cpu_work(units);
            // lab6 Challenge 1 2412103: measure one burst, then repeat it.
            if (BENCH_SCENARIO == 4) {
                cprintf("BENCH yield job=%d\n", i);
                yield();
                cprintf("BENCH resume job=%d\n", i);
                cpu_work(units);
            }
            cprintf("BENCH finish job=%d\n", i);
            exit(i);
        }
        // Parent's CPU work delays later arrivals without assuming sleep exists.
        if (BENCH_SCENARIO == 2)
            cpu_work(2);
    }
    for (int i = 0; i < 4; i++)
        assert(waitpid(pids[i], &status) == 0 && status == i);
    cprintf("sched_bench pass.\n");
    return 0;
}
