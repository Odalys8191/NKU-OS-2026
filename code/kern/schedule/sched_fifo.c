// lab6 Challenge 1 2412266: non-preemptive FIFO / FCFS.
#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>

static void FIFO_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}

static void FIFO_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc != idleproc && proc->state == PROC_RUNNABLE);
    assert(proc->rq == NULL && list_empty(&proc->run_link));
    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}

static void FIFO_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    assert(proc->rq == rq && !list_empty(&proc->run_link));
    assert(rq->proc_num > 0);
    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}

static struct proc_struct *FIFO_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list)) {
        assert(rq->proc_num == 0);
        return NULL;
    }
    return le2proc(list_next(&rq->run_list), run_link);
}

static void FIFO_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    // Timer delivery continues, but FIFO never requests timeslice preemption.
    // Do not clear a pending yield/exit request from another subsystem.
    (void)rq;
    (void)proc;
}

struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = FIFO_init,
    .enqueue = FIFO_enqueue,
    .dequeue = FIFO_dequeue,
    .pick_next = FIFO_pick_next,
    .proc_tick = FIFO_proc_tick,
};
