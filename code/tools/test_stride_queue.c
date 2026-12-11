/* Host test: uses the real PCB, queue, skew heap and Stride callbacks.
 * This does not replace RV64/QEMU or the course grader.
 */
#include "../kern/schedule/default_sched_stride.c"
#include <string.h>

extern int printf(const char *, ...);
extern int vprintf(const char *, va_list);
extern void exit(int) __attribute__((noreturn));

void __panic(const char *file, int line, const char *fmt, ...)
{
    va_list ap;
    printf("FAIL %s:%d: ", file, line);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    exit(1);
}

static unsigned check_tree(skew_heap_entry_t *node, skew_heap_entry_t *parent,
                           struct run_queue *rq, unsigned depth)
{
    if (node == NULL)
        return 0;
    assert(depth < 32);
    assert(node->parent == parent);
    assert(le2proc(node, lab6_run_pool)->rq == rq);
    if (parent != NULL)
        assert(proc_stride_comp_f(parent, node) <= 0);
    return 1 + check_tree(node->left, node, rq, depth + 1)
             + check_tree(node->right, node, rq, depth + 1);
}

static void check_queue(struct run_queue *rq)
{
    assert(check_tree(rq->lab6_run_pool, NULL, rq, 0) == rq->proc_num);
    assert(list_empty(&rq->run_list));
}

static void check_detached(struct proc_struct *p)
{
    assert(p->rq == NULL);
    assert(p->lab6_run_pool.parent == NULL);
    assert(p->lab6_run_pool.left == NULL);
    assert(p->lab6_run_pool.right == NULL);
}

static void compare_case(uint32_t a, uint32_t b, int expected)
{
    struct proc_struct pa = {0}, pb = {0};
    pa.lab6_stride = a;
    pb.lab6_stride = b;
    int result = proc_stride_comp_f(&pa.lab6_run_pool, &pb.lab6_run_pool);
    assert(result == expected);
    printf("compare(%08x,%08x)=%d\n", a, b, result);
}

static void check_scheduler(void)
{
    struct sched_class *sc = &stride_sched_class;
    assert(strcmp(sc->name, "stride_scheduler") == 0);
    assert(sc->init == stride_init && sc->enqueue == stride_enqueue);
    assert(sc->dequeue == stride_dequeue && sc->pick_next == stride_pick_next);
    assert(sc->proc_tick == stride_proc_tick);
    struct run_queue rq = {0};
    sc->init(&rq);
    assert(sc->pick_next(&rq) == NULL && rq.proc_num == 0);

    /* Zero weight, normal weight, truncation, and both step-floor boundaries. */
    uint32_t weights[] = {0, 1, 2, 3, BIG_STRIDE, BIG_STRIDE + 1U, 0xffffffffU};
    uint32_t steps[] = {BIG_STRIDE, BIG_STRIDE, 1073741823U, 715827882U, 1, 1, 1};
    for (unsigned i = 0; i < sizeof(weights) / sizeof(weights[0]); i++) {
        struct proc_struct p = {0};
        p.lab6_priority = weights[i];
        p.lab6_stride = 0xfffffff0U;
        sc->enqueue(&rq, &p);
        struct run_queue saved_rq = rq;
        struct proc_struct saved_p = p;
        assert(sc->pick_next(&rq) == &p);
        assert(p.lab6_stride == (uint32_t)(0xfffffff0U + steps[i]));
        saved_p.lab6_stride = p.lab6_stride;
        saved_rq.lab6_stride_v = 0xfffffff0U;
        assert(memcmp(&saved_p, &p, sizeof(p)) == 0);
        assert(memcmp(&saved_rq, &rq, sizeof(rq)) == 0);
        sc->dequeue(&rq, &p); /* required framework order */
        check_detached(&p);
        assert(rq.proc_num == 0 && rq.lab6_run_pool == NULL);
    }
    printf("PASS empty pick, callback bindings, weights 0/1/2/3/BIG/BIG+1/UINT32_MAX, wrap\n");

    /* Updating a root can violate heap order until immediate removal. */
    struct proc_struct a = {0}, b = {0}, c = {0};
    a.lab6_priority = 1;
    b.lab6_priority = c.lab6_priority = 2;
    b.lab6_stride = 10;
    c.lab6_stride = 20;
    sc->enqueue(&rq, &a);
    sc->enqueue(&rq, &b);
    sc->enqueue(&rq, &c);
    assert(sc->pick_next(&rq) == &a);
    assert(a.lab6_stride == BIG_STRIDE && b.lab6_stride == 10 && c.lab6_stride == 20);
    assert(rq.lab6_run_pool == &a.lab6_run_pool && rq.proc_num == 3 && a.rq == &rq);
    sc->dequeue(&rq, &a);
    check_queue(&rq);
    assert(rq.lab6_run_pool == &b.lab6_run_pool && rq.proc_num == 2);
    sc->dequeue(&rq, &b);
    sc->dequeue(&rq, &c);
    printf("PASS selected-only increment, unchanged membership/count, immediate root removal\n");

    a.time_slice = 2;
    a.need_resched = 0;
    sc->proc_tick(&rq, &a);
    assert(a.time_slice == 1 && a.need_resched == 0);
    sc->proc_tick(&rq, &a);
    assert(a.time_slice == 0 && a.need_resched == 1);
    sc->proc_tick(&rq, &a);
    assert(a.time_slice == 0 && a.need_resched == 1);
    a.need_resched = 0;
    sc->proc_tick(&rq, &a);
    assert(a.time_slice == 0 && a.need_resched == 1);
    a.time_slice = 2;
    sc->proc_tick(&rq, &a);
    assert(a.time_slice == 1 && a.need_resched == 1);
    printf("PASS tick 2->1->0->0, zero requests reschedule, existing request preserved\n");
}

/* P3: explicit expected/observed cases through the exported real class.
 * No call to pick_next is allowed twice without the framework dequeue.
 */
static void boundary_row(const char *name, unsigned expected, unsigned actual)
{
    printf("CASE %-36s expected=%u actual=%u\n", name, expected, actual);
    assert(expected == actual);
}

static void check_p3_boundaries(void)
{
    struct sched_class *sc = &stride_sched_class;
    struct run_queue rq = {0};
    struct proc_struct a = {0}, b = {0}, c = {0};
    sc->init(&rq);
    boundary_row("empty pick is NULL", 1, sc->pick_next(&rq) == NULL);
    a.pid = 101; b.pid = 102; c.pid = 103;
    a.lab6_priority = b.lab6_priority = c.lab6_priority = 0xffffffffU;
    a.lab6_stride = b.lab6_stride = 7;
    sc->enqueue(&rq, &a);
    struct proc_struct *p = sc->pick_next(&rq);
    boundary_row("single node PID", 101, p->pid);
    sc->dequeue(&rq, p);
    a.lab6_stride = 7;
    sc->enqueue(&rq, &a); sc->enqueue(&rq, &b);
    boundary_row("equal keys compare", 0,
                 proc_stride_comp_f(&a.lab6_run_pool, &b.lab6_run_pool));
    p = sc->pick_next(&rq);
    /* Equal-key ordering is not an API guarantee: accept either tied PID. */
    boundary_row("equal keys selected PID in {101,102}", 1,
                 p->pid == 101 || p->pid == 102);
    printf("DETAIL equal-key selected PID=%d\n", p->pid);
    sc->dequeue(&rq, p);
    sc->dequeue(&rq, a.rq == &rq ? &a : &b);

    a.lab6_stride = 10; b.lab6_stride = 20; c.lab6_stride = 30;
    sc->enqueue(&rq, &a); sc->enqueue(&rq, &b); sc->enqueue(&rq, &c);
    boundary_row("PID102 is non-root", 1, b.lab6_run_pool.parent != NULL);
    sc->dequeue(&rq, &b);
    boundary_row("non-root removal count", 2, rq.proc_num);
    check_detached(&b); check_queue(&rq);
    sc->enqueue(&rq, &b);
    boundary_row("re-entry count", 3, rq.proc_num);
    boundary_row("re-entry retains stride", 20, b.lab6_stride);
    sc->enqueue(&rq, &b);
    boundary_row("duplicate enqueue count", 3, rq.proc_num);
    sc->dequeue(&rq, &a); sc->dequeue(&rq, &b); sc->dequeue(&rq, &c);

    a.lab6_priority = 0; a.lab6_stride = 0;
    sc->enqueue(&rq, &a); p = sc->pick_next(&rq);
    boundary_row("weight0 increment", 0x7fffffffU, p->lab6_stride);
    boundary_row("stored weight0 unchanged", 0, p->lab6_priority);
    sc->dequeue(&rq, p);
    a.lab6_priority = 0xffffffffU; a.lab6_stride = 0;
    sc->enqueue(&rq, &a); p = sc->pick_next(&rq);
    boundary_row("UINT32_MAX weight increment", 1, p->lab6_stride);
    sc->dequeue(&rq, p);
    a.time_slice = 1; a.need_resched = 0; sc->proc_tick(&rq, &a);
    boundary_row("tick1->0 time_slice", 0, a.time_slice);
    boundary_row("tick1->0 need_resched", 1, a.need_resched);

    /* Logical keys [2^32-16, 2^32+16, 2^32+32], span=48 < 2^31.
     * Weight2 advances PID101 by 0x3fffffff across UINT32_MAX.
     * After pick/dequeue/enqueue the span is 0x3fffffdf < 2^31.
     */
    a.lab6_stride = 0xfffffff0U;
    b.lab6_stride = 0x10U; c.lab6_stride = 0x20U;
    a.lab6_priority = b.lab6_priority = c.lab6_priority = 2;
    sc->enqueue(&rq, &b); sc->enqueue(&rq, &c); sc->enqueue(&rq, &a);
    p = sc->pick_next(&rq);
    boundary_row("wrapped initial minimum PID", 101, p->pid);
    boundary_row("overflow addition result", 0x3fffffefU, p->lab6_stride);
    sc->dequeue(&rq, p); sc->enqueue(&rq, p); check_queue(&rq);
    boundary_row("after re-enqueue count", 3, rq.proc_num);
    p = sc->pick_next(&rq);
    boundary_row("next PID after wrap/re-entry", 102, p->pid);
    sc->dequeue(&rq, p);
    sc->dequeue(&rq, &a); sc->dequeue(&rq, &c);
    check_queue(&rq);
}

int main(void)
{
    assert(BIG_STRIDE == 0x7fffffffU);
    compare_case(1, 2, -1);
    compare_case(2, 1, 1);
    compare_case(7, 7, 0);
    compare_case(0xfffffff0U, 0x00000010U, -1);
    compare_case(0x00000010U, 0xfffffff0U, 1);
    compare_case(0, 0x7fffffffU, -1);
    compare_case(0x7fffffffU, 0, 1);
    printf("Half-circle difference excluded: logical direction is ambiguous.\n");

    struct run_queue rq = {0}, other = {0};
    struct proc_struct a = {0}, b = {0}, c = {0};
    stride_init(&rq);
    stride_init(&other);
    assert(rq.max_time_slice == MAX_TIME_SLICE && rq.proc_num == 0);
    assert(rq.lab6_run_pool == NULL);
    check_queue(&rq);
    a.lab6_stride = 10;
    b.lab6_stride = 20;
    c.lab6_stride = 30;
    b.time_slice = 2;
    c.time_slice = MAX_TIME_SLICE + 1;
    stride_enqueue(&rq, &a);
    assert(rq.lab6_run_pool == &a.lab6_run_pool && a.rq == &rq);
    assert(rq.proc_num == 1 && a.time_slice == MAX_TIME_SLICE);
    printf("enqueue A: root=A rq=queue proc_num=1 time_slice=%d stride=%u\n",
           a.time_slice, a.lab6_stride);
    stride_dequeue(&rq, &a);
    assert(rq.lab6_run_pool == NULL && rq.proc_num == 0);
    check_detached(&a);
    assert(a.time_slice == MAX_TIME_SLICE && a.lab6_stride == 10);
    printf("dequeue A: root=NULL rq=NULL proc_num=0 time_slice=%d stride=%u\n",
           a.time_slice, a.lab6_stride);

    stride_enqueue(&rq, &a);
    stride_enqueue(&rq, &b);
    stride_enqueue(&rq, &c);
    assert(b.time_slice == 2 && c.time_slice == MAX_TIME_SLICE);
    struct run_queue before_rq = rq;
    struct proc_struct before_b = b;
    stride_enqueue(&rq, &b);
    assert(memcmp(&rq, &before_rq, sizeof(rq)) == 0);
    assert(memcmp(&b, &before_b, sizeof(b)) == 0);
    stride_dequeue(&other, &b);
    assert(memcmp(&rq, &before_rq, sizeof(rq)) == 0);
    assert(memcmp(&b, &before_b, sizeof(b)) == 0);
    check_queue(&rq);
    assert(b.lab6_run_pool.parent != NULL);
    stride_dequeue(&rq, &b); /* non-root */
    check_detached(&b);
    assert(rq.proc_num == 2 && rq.lab6_run_pool == &a.lab6_run_pool);
    check_queue(&rq);
    stride_dequeue(&rq, &a); /* root with child C */
    check_detached(&a);
    assert(rq.proc_num == 1 && rq.lab6_run_pool == &c.lab6_run_pool);
    check_queue(&rq);
    stride_dequeue(&rq, &c); /* last node */
    check_detached(&c);
    assert(rq.proc_num == 0 && rq.lab6_run_pool == NULL);
    stride_dequeue(&rq, &c);
    assert(rq.proc_num == 0);
    b.time_slice = -1;
    stride_enqueue(&rq, &b);
    assert(b.lab6_stride == 20 && b.time_slice == MAX_TIME_SLICE);
    stride_dequeue(&rq, &b);
    printf("PASS root/non-root/last removal, duplicate enqueue, re-entry, slices\n");

    /* Fixed workload: wraparound, equal keys, repeated arbitrary removals. */
    struct proc_struct procs[24] = {0};
    uint32_t seed = 6;
    for (unsigned i = 0; i < 24; i++)
        procs[i].lab6_stride = 0xffffff00U + (i % 12) * 64;
    for (unsigned i = 0; i < 4096; i++) {
        seed = seed * 1664525U + 1013904223U;
        struct proc_struct *p = &procs[(seed >> 16) % 24];
        if (p->rq == NULL)
            stride_enqueue(&rq, p);
        else {
            stride_dequeue(&rq, p);
            check_detached(p);
        }
        check_queue(&rq);
        for (unsigned j = 0; j < 24; j++)
            if (procs[j].rq != NULL)
                assert(proc_stride_comp_f(rq.lab6_run_pool,
                                         &procs[j].lab6_run_pool) <= 0);
    }
    for (unsigned i = 0; i < 24; i++)
        stride_dequeue(&rq, &procs[i]);
    check_queue(&rq);
    assert(rq.proc_num == 0);
    printf("PASS 4096 queue operations, 24 PCBs, seed=6, wrapped/equal keys\n");
    check_scheduler();
    check_p3_boundaries();
    return 0;
}
