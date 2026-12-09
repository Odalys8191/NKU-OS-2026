// lab6 Challenge 1 2412103: non-preemptive shortest job first.
#include <default_sched.h>
#include <sched_burst.h>

static struct proc_struct *SJF_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *head = &rq->run_list;

    for (list_entry_t *entry = list_next(head); entry != head; entry = list_next(entry)) {
        struct proc_struct *proc = le2proc(entry, run_link);
        if (best == NULL || burst_service(proc) < burst_service(best))
            best = proc;
    }

    return best;
}

struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler",
    .init = burst_init,
    .enqueue = burst_enqueue,
    .dequeue = burst_dequeue,
    .pick_next = SJF_pick_next,
    .proc_tick = burst_tick,
};
