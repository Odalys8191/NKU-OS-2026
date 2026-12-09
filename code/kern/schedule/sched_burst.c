// lab6 Challenge 1 2412103: burst estimates shared by SJF and HRRN.
#include <assert.h>
#include <clock.h>
#include <default_sched.h>
#include <sched_burst.h>

static struct {
    size_t ready_since;
    // While running, count CPU ticks. While queued, store the estimate.
    uint32_t service_ticks;
} burst[MAX_PID];

void burst_init(struct run_queue *rq)
{
    fifo_sched_class.init(rq);
}

void burst_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    fifo_sched_class.enqueue(rq, proc);
    assert(proc->pid > 0 && proc->pid < MAX_PID);

    // A new process may reuse a PID. Its first enqueue precedes its first run.
    if (proc->runs == 0)
        burst[proc->pid].service_ticks = MAX_TIME_SLICE;
    else if (burst[proc->pid].service_ticks == 0)
        burst[proc->pid].service_ticks = 1;

    burst[proc->pid].ready_since = ticks;
}

void burst_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    fifo_sched_class.dequeue(rq, proc);
    burst[proc->pid].service_ticks = 0;
}

void burst_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (burst[proc->pid].service_ticks < (uint32_t)-1)
        burst[proc->pid].service_ticks++;
}

uint32_t burst_service(const struct proc_struct *proc)
{
    return burst[proc->pid].service_ticks;
}

size_t burst_ready_since(const struct proc_struct *proc)
{
    return burst[proc->pid].ready_since;
}
