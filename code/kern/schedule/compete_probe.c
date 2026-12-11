// lab6 Challenge 1 2412566: instrumentation only; no scheduler policy changes.
#ifdef LAB6_COMPETE
#ifndef LAB6_SCHED_STATS
#error LAB6_COMPETE requires LAB6_SCHED_STATS
#endif
#include <proc.h>
#include <sched.h>
#include <clock.h>
#include <sync.h>
#include <stdio.h>
#include <assert.h>
#include <compete_probe.h>
static struct proc_struct *jobs[3];
static size_t base_cpu[3], base_wait[3], base_switch[3];
static size_t start, end;
static int ready, active;
static size_t ready_wait(struct proc_struct *p) {
    return p->sched_wait + (p->rq != NULL ? ticks - p->sched_enqueued : 0);
}
int compete_ready(void) {
    bool flag;
    local_intr_save(flag);
    assert(ready < 3);
    jobs[ready++] = current;
    cprintf("COMP READY pid=%d weight=%u tick=%lu\n", current->pid,
            current->lab6_priority, ticks);
    if (ready < 3) {
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
    } else {
        for (int i = 0; i < 2; i++) wakeup_proc(jobs[i]);
        start = ticks;
        end = start + 600;
        for (int i = 0; i < 3; i++) {
            base_cpu[i] = jobs[i]->sched_cpu;
            base_wait[i] = ready_wait(jobs[i]);
            base_switch[i] = jobs[i]->sched_switches;
        }
        active = 1;
        cprintf("COMP WINDOW start=%lu end=%lu recovery_end=%lu\n", start, end, end+200);
    }
    local_intr_restore(flag);
    return end * 10;
}
void compete_tick(void) {
    if (!active || ticks != end) return;
    active = 0;
    for (int i = 0; i < 3; i++) {
        struct proc_struct *p = jobs[i];
        cprintf("COMP SAMPLE pid=%d weight=%u start=%lu end=%lu cpu=%lu wait=%lu switches=%lu\n",
                p->pid, p->lab6_priority, start, end, p->sched_cpu-base_cpu[i],
                ready_wait(p)-base_wait[i], p->sched_switches-base_switch[i]);
    }
}
#endif
