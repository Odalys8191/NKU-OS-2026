// lab6 Challenge 1 2412566: three CPU-bound jobs; no yield in the window.
#include <ulib.h>
#include <stdio.h>
#include <unistd.h>
static unsigned enter_barrier(unsigned weight) {
    register uintptr_t a0 asm("a0") = SYS_lab6_set_priority;
    register uintptr_t a1 asm("a1") = weight;
    asm volatile("ecall" : "+r"(a0) : "r"(a1) : "memory");
    return a0;
}
int main(void) {
    int pids[3], status;
    const unsigned weights[3] = {2, 4, 4};
    cprintf("COMP workload=continuous weights=2,4,4 window_ticks=600 recovery_ticks=200\n");
    for (int i = 0; i < 3; i++) {
        pids[i] = fork();
        assert(pids[i] >= 0);
        if (pids[i] == 0) {
            unsigned end = enter_barrier(weights[i]);
            unsigned progress = 0, in_window = 0;
            volatile unsigned value = 1;
            while (gettime_msec() < end) {
                for (int j=0; j<1000; j++) value = value*1664525u+1013904223u;
                in_window++;
            }
            cprintf("COMP WINDOW_DONE job=%d pid=%d observed_ms=%u end_ms=%u chunks=%u\n",
                    i, getpid(), gettime_msec(), end, in_window);
            if (i == 0) {
                while (gettime_msec() < end+2000) {
                    for (int j=0; j<1000; j++) value = value*1664525u+1013904223u;
                    progress++;
                }
                assert(progress > 0);
                cprintf("COMP RECOVERY pid=%d chunks=%u observed_ms=%u\n", getpid(), progress, gettime_msec());
            }
            exit(i);
        }
    }
    for (int i=0; i<3; i++) assert(waitpid(pids[i], &status)==0 && status==i);
    cprintf("sched_compete pass.\n");
    return 0;
}
