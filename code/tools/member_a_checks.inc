/* 2412266: compiled only by test_member_a.py in an isolated kernel copy.
 * Calls the production PCB allocator, FIFO class and scheduling framework.
 */
#include <default_sched.h>
#include <clock.h>

static int a_tick_calls;
static void a_tick_probe(struct run_queue *rq, struct proc_struct *proc)
{
    // A test spy for framework routing, not an RR implementation.
    a_tick_calls++;
    assert(rq != NULL && proc == current);
    proc->time_slice--;
    if (proc->time_slice == 0)
        proc->need_resched = 1;
}

static void member_a_boot_checks(void)
{
    size_t free_before = nr_free_pages();
    struct proc_struct *p = alloc_proc();
    assert(p != NULL && p->state == PROC_UNINIT && p->pid == -1);
    assert(p->rq == NULL && list_empty(&p->run_link));
    assert(p->time_slice == 0 && p->lab6_stride == 0 && p->lab6_priority == 1);
    assert(p->lab6_run_pool.left == NULL && p->lab6_run_pool.right == NULL);
    assert(p->lab6_run_pool.parent == NULL);
    assert(p->mm == NULL && p->tf == NULL && p->pgdir == boot_pgdir_pa);
    assert(p->cptr == NULL && p->yptr == NULL && p->optr == NULL);
    kfree(p);
    assert(nr_free_pages() == free_before);
    cprintf("[A] PCB initialization PASS\n");

    struct run_queue q;
    struct proc_struct jobs[3];
    fifo_sched_class.init(&q);
    assert(q.proc_num == 0 && q.max_time_slice == MAX_TIME_SLICE);
    assert(fifo_sched_class.pick_next(&q) == NULL);
    for (int i = 0; i < 3; i++) {
        memset(&jobs[i], 0, sizeof(jobs[i]));
        jobs[i].state = PROC_RUNNABLE;
        list_init(&jobs[i].run_link);
        fifo_sched_class.enqueue(&q, &jobs[i]);
    }
#ifdef A_NEGATIVE_DUPLICATE
    fifo_sched_class.enqueue(&q, &jobs[0]);
    panic("duplicate enqueue was not rejected");
#endif
#ifdef A_NEGATIVE_WRONG_QUEUE
    struct run_queue wrong;
    fifo_sched_class.init(&wrong);
    fifo_sched_class.dequeue(&wrong, &jobs[0]);
    panic("wrong queue was not rejected");
#endif
    assert(q.proc_num == 3 && fifo_sched_class.pick_next(&q) == &jobs[0]);
    assert(fifo_sched_class.pick_next(&q) == &jobs[0] && q.proc_num == 3);
    fifo_sched_class.dequeue(&q, &jobs[1]); // arbitrary removal preserves order
    fifo_sched_class.enqueue(&q, &jobs[1]); // rejoin at tail
    const int order[] = {0, 2, 1};
    for (int i = 0; i < 3; i++) {
        p = fifo_sched_class.pick_next(&q);
        assert(p == &jobs[order[i]]);
        fifo_sched_class.dequeue(&q, p);
        assert(p->rq == NULL && list_empty(&p->run_link));
    }
    assert(q.proc_num == 0 && fifo_sched_class.pick_next(&q) == NULL);
    jobs[0].time_slice = 1;
    jobs[0].need_resched = 0;
    for (int i = 0; i < 100; i++)
        fifo_sched_class.proc_tick(&q, &jobs[0]);
    assert(jobs[0].time_slice == 1 && jobs[0].need_resched == 0);
    jobs[0].need_resched = 1;
    fifo_sched_class.proc_tick(&q, &jobs[0]);
    assert(jobs[0].need_resched == 1);
    cprintf("[A] FIFO order removal requeue empty and nonpreemption PASS\n");

    // Deliver a timer trap before interrupts are enabled, including current=NULL.
    struct trapframe tf;
    memset(&tf, 0, sizeof(tf));
    tf.cause = ((uintptr_t)1 << 63) | IRQ_S_TIMER;
    struct proc_struct *saved = current;
    size_t before = ticks;
    current = NULL;
    trap(&tf);
    assert(ticks == before + 1);
    current = &jobs[0];
    jobs[0].need_resched = 0;
    jobs[0].time_slice = 1;
    tf.status = SSTATUS_SPP;
    trap(&tf);
    assert(ticks == before + 2 && jobs[0].time_slice == 1);
    assert(jobs[0].need_resched == 0 && jobs[0].tf == NULL);
    void (*saved_tick)(struct run_queue *, struct proc_struct *) = fifo_sched_class.proc_tick;
    fifo_sched_class.proc_tick = a_tick_probe;
    trap(&tf);
    assert(a_tick_calls == 1 && jobs[0].time_slice == 0 && jobs[0].need_resched == 1);
    fifo_sched_class.proc_tick = saved_tick;
    current = saved;
    idleproc->need_resched = 0;
    trap(&tf);
    assert(ticks == before + 4 && idleproc->need_resched == 1);
    cprintf("[A] timer null current policy dispatch and idle reschedule PASS\n");

    struct run_queue *ready = initproc->rq;
    assert(ready != NULL && ready->proc_num == 1);
    fifo_sched_class.dequeue(ready, initproc);
    schedule();
    assert(current == idleproc && ready->proc_num == 0 && idleproc->rq == NULL);
    fifo_sched_class.enqueue(ready, initproc);
    idleproc->need_resched = 1;
    cprintf("[A] empty run queue selects idle PASS\n");
}

static int a_events[16], a_event_count;
static struct proc_struct *a_sleeper;

static int a_yield_worker(void *arg)
{
    int id = (int)(uintptr_t)arg;
    assert(current->rq == NULL && list_empty(&current->run_link));
    a_events[a_event_count++] = id;
    schedule();
    assert(current->rq == NULL);
    a_events[a_event_count++] = id + 10;
    return id;
}

static int a_sleep_worker(void *arg)
{
    a_sleeper = current;
    a_events[a_event_count++] = 20;
    current->state = PROC_SLEEPING;
    current->wait_state = WT_CHILD;
    schedule();
    assert(current->state == PROC_RUNNABLE && current->wait_state == 0);
    assert(current->rq == NULL);
    a_events[a_event_count++] = 22;
    return 0;
}

static int a_wake_worker(void *arg)
{
    assert(a_sleeper != NULL && a_sleeper->state == PROC_SLEEPING);
    assert(a_sleeper->rq == NULL);
    a_events[a_event_count++] = 21;
    wakeup_proc(a_sleeper);
    assert(a_sleeper->rq != NULL && a_sleeper->wait_state == 0);
    return 0;
}

static void member_a_thread_checks(void)
{
    int pids[3], code;
    size_t before = nr_free_pages();
    a_event_count = 0;
    for (int i = 0; i < 3; i++) {
        pids[i] = kernel_thread(a_yield_worker, (void *)(uintptr_t)i, 0);
        assert(pids[i] > 0);
    }
    for (int i = 0; i < 3; i++)
        assert(do_wait(pids[i], &code) == 0 && code == i);
    assert(a_event_count == 6);
    for (int i = 0; i < 3; i++)
        assert(a_events[i] == i && a_events[i + 3] == i + 10);
    cprintf("[A] real context switches FIFO yield and wait PASS\n");

    a_event_count = 0;
    pids[0] = kernel_thread(a_sleep_worker, NULL, 0);
    pids[1] = kernel_thread(a_wake_worker, NULL, 0);
    assert(pids[0] > 0 && pids[1] > 0);
    assert(do_wait(pids[0], &code) == 0 && code == 0);
    assert(do_wait(pids[1], &code) == 0 && code == 0);
    assert(a_event_count == 3 && a_events[0] == 20 && a_events[1] == 21 && a_events[2] == 22);
    assert(nr_free_pages() == before);
    cprintf("[A] blocked wakeup exit and page reclamation PASS\n");

    // All workers are gone: selecting current again must not duplicate its node.
    struct proc_struct *self = current;
    for (int i = 0; i < 10; i++) {
        schedule();
        assert(current == self && self->rq == NULL && list_empty(&self->run_link));
    }
    cprintf("[A] sole runnable process repeated scheduling PASS\n");
}
