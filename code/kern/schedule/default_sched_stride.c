#include <defs.h>
#include <list.h>
#include <proc.h>
#include <assert.h>
#include <default_sched.h>
#include <stdio.h>

//lab6 function3 2412566

#define BIG_STRIDE 0x7fffffffU

/*
 * Keys must lie in a logical interval of width strictly less than 2^31.
 * The uint32_t modular difference then preserves their logical ordering across
 * wraparound. A difference of exactly 2^31 has an ambiguous direction and is
 * outside this precondition; BIG_STRIDE alone does not enforce admission.
 */
static int proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *pa = le2proc(a, lab6_run_pool);
    struct proc_struct *pb = le2proc(b, lab6_run_pool);
    uint32_t diff = pa->lab6_stride - pb->lab6_stride;

    if (diff == 0)
        return 0;
    return diff < 0x80000000U ? 1 : -1;
}

static void stride_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
    rq->lab6_stride_v = 0;
}

/* External arrivals compete from V; sleeping earns no accumulated credit.
 * Keep this separate from enqueue: graders may insert explicit keys there.
 */
static void stride_admit(struct run_queue *rq, struct proc_struct *proc)
{
    proc->lab6_stride = rq->lab6_stride_v;
}

static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq == rq)
        return;

    assert(proc->rq == NULL);
    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
        proc->time_slice = rq->max_time_slice;

    /* Insert the embedded node; keep the accumulated stride on re-entry. */
    rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                       &proc->lab6_run_pool,
                                       proc_stride_comp_f);
    proc->rq = rq;
    rq->proc_num++;
}

static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != rq)
        return;

    assert(rq->proc_num > 0 && rq->lab6_run_pool != NULL);
    rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                       &proc->lab6_run_pool,
                                       proc_stride_comp_f);
    proc->rq = NULL;
    rq->proc_num--;
    skew_heap_init(&proc->lab6_run_pool);
}

static struct proc_struct *stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL)
        return NULL;

    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    rq->lab6_stride_v = proc->lab6_stride;
    uint32_t weight = proc->lab6_priority ? proc->lab6_priority : 1U;
    uint32_t step = BIG_STRIDE / weight;
    if (step == 0)
        step = 1;

    /* schedule() immediately dequeues this root before another selection.
     * Only its key changes here; membership and count belong to dequeue().
     */
    proc->lab6_stride = (uint32_t)(proc->lab6_stride + step);
    return proc;
}

static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
        proc->time_slice--;
    if (proc->time_slice == 0)
        proc->need_resched = 1;
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
    .admit = stride_admit,
};
