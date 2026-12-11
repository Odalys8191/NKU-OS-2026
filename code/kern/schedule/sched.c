#include <list.h>
#include <sync.h>
#include <proc.h>
#include <sched.h>
#include <stdio.h>
#include <assert.h>
#include <default_sched.h>
#include <clock.h>
#include <compete_probe.h>

// lab6 2412266: no alias or substitute for unfinished RR/Stride modules.
#ifndef SCHED_CLASS
#define SCHED_CLASS fifo_sched_class
#endif

// the list of timer
static list_entry_t timer_list;

static struct sched_class *sched_class;

static struct run_queue *rq;

static inline void
sched_class_enqueue(struct proc_struct *proc)
{
    if (proc != idleproc)
    {
#ifdef LAB6_SCHED_STATS
        if (!proc->sched_admitted) {
            proc->sched_admitted = 1;
            proc->sched_arrival = ticks;
        }
        proc->sched_enqueued = ticks;
#endif
        sched_class->enqueue(rq, proc);
    }
}

static inline void
sched_class_dequeue(struct proc_struct *proc)
{
    sched_class->dequeue(rq, proc);
#ifdef LAB6_SCHED_STATS
    proc->sched_wait += ticks - proc->sched_enqueued;
#endif
}

static inline struct proc_struct *
sched_class_pick_next(void)
{
    return sched_class->pick_next(rq);
}

void sched_class_proc_tick(struct proc_struct *proc)
{
    if (proc != idleproc)
    {
#ifdef LAB6_SCHED_STATS
        proc->sched_cpu++;
#ifdef LAB6_COMPETE
        compete_tick();
#endif
#endif
        sched_class->proc_tick(rq, proc);
    }
    else
    {
        proc->need_resched = 1;
    }
}

static struct run_queue __rq;

void sched_init(void)
{
    list_init(&timer_list);

    sched_class = &SCHED_CLASS;

    rq = &__rq;
    rq->max_time_slice = MAX_TIME_SLICE;
    sched_class->init(rq);

    cprintf("sched class: %s\n", sched_class->name);
}

void wakeup_proc(struct proc_struct *proc)
{
    assert(proc->state != PROC_ZOMBIE);
    bool intr_flag;
    local_intr_save(intr_flag);
    {
        if (proc->state != PROC_RUNNABLE)
        {
#ifdef LAB6_STRIDE_ADMISSION_TRACE
            // lab6 function3 2412566: test-build evidence of real fork/wait wakeups.
            int first_ready = proc->state == PROC_UNINIT;
            uint32_t old_stride = proc->lab6_stride;
#endif
            proc->state = PROC_RUNNABLE;
            proc->wait_state = 0;
            if (proc != current)
            {
                // lab6 function3 2412566: only an external state transition admits.
                if (proc != idleproc && sched_class->admit != NULL)
                    sched_class->admit(rq, proc);
#ifdef LAB6_STRIDE_ADMISSION_TRACE
                if (proc != idleproc && sched_class == &stride_sched_class)
                    cprintf("STRIDE ADMIT pid=%d reason=%s old=%u V=%u key=%u\n",
                            proc->pid, first_ready ? "first" : "wake", old_stride,
                            rq->lab6_stride_v, proc->lab6_stride);
#endif
                sched_class_enqueue(proc);
            }
        }
        else
        {
            warn("wakeup runnable process.\n");
        }
    }
    local_intr_restore(intr_flag);
}

//lab4 2412266: migrate switching, use the Lab6 scheduling-class interfaces.
//lab6 2412266: a running process is detached from the ready queue.
void schedule(void)
{
    bool intr_flag;
    local_intr_save(intr_flag);
    assert(current != NULL);
    current->need_resched = 0;
    if (current->state == PROC_RUNNABLE)
        sched_class_enqueue(current);

    struct proc_struct *next = sched_class_pick_next();
    if (next != NULL)
        sched_class_dequeue(next);
    else
        next = idleproc;

    assert(next != NULL && next->state == PROC_RUNNABLE);
    next->runs++;
#ifdef LAB6_SCHED_STATS
    if (next != idleproc && !next->sched_started) {
        next->sched_started = 1;
        next->sched_first = ticks;
    }
    if (next != current && next != idleproc)
        next->sched_switches++;
#endif
    if (next != current)
        proc_run(next);
    local_intr_restore(intr_flag);
}
