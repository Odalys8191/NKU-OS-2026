// lab6 Challenge 1 2412103: non-preemptive highest response ratio next.
#include <clock.h>
#include <default_sched.h>
#include <sched_burst.h>

static struct proc_struct *HRRN_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    size_t now = ticks;
    size_t best_wait = 0;
    uint32_t best_service = 1;
    list_entry_t *head = &rq->run_list;

    for (list_entry_t *entry = list_next(head); entry != head; entry = list_next(entry)) {
        struct proc_struct *proc = le2proc(entry, run_link);
        size_t wait = now - burst_ready_since(proc);
        uint32_t service = burst_service(proc);

        // Compare 1 + wait/service using exact cross-products. A 64-bit
        // wait times a 32-bit service fits in 128 bits without division.
        if (best == NULL ||
            (__uint128_t)wait * best_service > (__uint128_t)best_wait * service) {
            best = proc;
            best_wait = wait;
            best_service = service;
        }
    }

    return best;
}

struct sched_class hrrn_sched_class = {
    .name = "HRRN_scheduler",
    .init = burst_init,
    .enqueue = burst_enqueue,
    .dequeue = burst_dequeue,
    .pick_next = HRRN_pick_next,
    .proc_tick = burst_tick,
};
