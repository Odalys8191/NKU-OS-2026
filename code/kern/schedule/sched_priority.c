// lab6 Challenge 1 2412566: higher numeric priority first, RR among equals.
#include <proc.h>
#include <default_sched.h>

static void priority_init(struct run_queue *rq)
{
    default_sched_class.init(rq);
}

static void priority_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    default_sched_class.enqueue(rq, proc);
}

static void priority_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    default_sched_class.dequeue(rq, proc);
}

static uint32_t effective_priority(const struct proc_struct *proc)
{
    return proc->lab6_priority == 0 ? 1 : proc->lab6_priority;
}

static struct proc_struct *priority_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *head = &rq->run_list;

    // O(n); strict comparison preserves queue order among equal priorities.
    for (list_entry_t *entry = list_next(head); entry != head; entry = list_next(entry)) {
        struct proc_struct *proc = le2proc(entry, run_link);
        if (best == NULL || effective_priority(proc) > effective_priority(best))
            best = proc;
    }
    return best;
}

static void priority_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    default_sched_class.proc_tick(rq, proc);
}

// RR queue operations are O(1). The framework requeues runnable current at
// the tail and removes the selected process. Wakeups and priority changes
// affect selection at the next normal scheduling point, without eager preemption.
struct sched_class priority_sched_class = {
    .name = "priority_scheduler",
    .init = priority_init,
    .enqueue = priority_enqueue,
    .dequeue = priority_dequeue,
    .pick_next = priority_pick_next,
    .proc_tick = priority_proc_tick,
};
