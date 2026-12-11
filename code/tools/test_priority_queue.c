/* lab6 Challenge 1 2412566: replay real priority and B's RR callbacks.
 * Runs on container amd64; does not replace real RV64/QEMU validation.
 */
#include "../kern/schedule/default_sched.c"
#include "../kern/schedule/sched_priority.c"
#include <string.h>
#include <stdarg.h>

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

static void prepare(struct proc_struct *p, uint32_t priority)
{
    memset(p, 0, sizeof(*p));
    list_init(&p->run_link);
    p->state = PROC_RUNNABLE;
    p->lab6_priority = priority;
}

int main(void)
{
    struct sched_class *sc = &priority_sched_class;
    struct run_queue rq = {0};
    struct proc_struct low, a, b, late;
    sc->init(&rq);
    assert(strcmp(sc->name, "priority_scheduler") == 0);
    assert(sc->pick_next(&rq) == NULL && rq.proc_num == 0);
    prepare(&low, 1);
    prepare(&a, 3);
    prepare(&b, 3);
    sc->enqueue(&rq, &low);
    sc->enqueue(&rq, &a);
    sc->enqueue(&rq, &b);
    printf("queue=[low:1,highA:3,highB:3], slice=%d\n", rq.max_time_slice);
    for (unsigned i = 0; i < 6; i++) {
        struct proc_struct *expected = i % 2 == 0 ? &a : &b;
        struct run_queue before = rq;
        assert(sc->pick_next(&rq) == expected);
        assert(memcmp(&before, &rq, sizeof(rq)) == 0);
        assert(expected->rq == &rq && rq.proc_num == 3);
        sc->dequeue(&rq, expected); // A's framework removes before running.
        assert(expected->rq == NULL && list_empty(&expected->run_link));
        expected->need_resched = 0;
        for (int tick = 1; tick <= rq.max_time_slice; tick++) {
            sc->proc_tick(&rq, expected);
            assert(expected->time_slice == rq.max_time_slice - tick);
            assert(expected->need_resched == (tick == rq.max_time_slice));
        }
        sc->proc_tick(&rq, expected);
        assert(expected->need_resched && expected->time_slice == 0);
        sc->enqueue(&rq, expected); // runnable current returns to tail.
        assert(expected->time_slice == rq.max_time_slice);
        assert(list_prev(&rq.run_list) == &expected->run_link);
        assert(low.rq == &rq && rq.proc_num == 3);
        printf("round=%u selected=high%c exhausted=1 requeued=tail low=waiting\n",
               i + 1, i % 2 == 0 ? 'A' : 'B');
    }
    sc->dequeue(&rq, &a); // blocked: do not requeue.
    assert(sc->pick_next(&rq) == &b);
    sc->dequeue(&rq, &b); // exited: do not requeue.
    assert(sc->pick_next(&rq) == &low);
    sc->dequeue(&rq, &low);
    assert(sc->pick_next(&rq) == NULL);
    printf("PASS low selected after high tasks block/exit; empty returns NULL\n");

    // Zero behaves as one, without modifying the stored priority.
    prepare(&a, 0);
    prepare(&b, 1);
    sc->enqueue(&rq, &a);
    sc->enqueue(&rq, &b);
    assert(sc->pick_next(&rq) == &a && a.lab6_priority == 0);
    sc->dequeue(&rq, &a);
    a.need_resched = 0;
    sc->enqueue(&rq, &a); // voluntary yield, preserving remaining slice.
    assert(sc->pick_next(&rq) == &b && a.time_slice == MAX_TIME_SLICE);
    sc->dequeue(&rq, &b);
    sc->dequeue(&rq, &a);
    printf("PASS zero=one, stable tie order and voluntary yield\n");

    prepare(&a, 1);
    prepare(&b, 2);
    prepare(&late, 0xffffffffU);
    sc->enqueue(&rq, &a);
    sc->enqueue(&rq, &b);
    assert(sc->pick_next(&rq) == &b);
    sc->dequeue(&rq, &b);
    b.need_resched = 0;
    sc->enqueue(&rq, &late); // new highest-priority arrival.
    assert(!b.need_resched); // enqueue does not force immediate preemption.
    b.lab6_priority = 0xffffffffU; // current changes its own priority.
    sc->enqueue(&rq, &b); // next normal scheduling point.
    assert(sc->pick_next(&rq) == &late);
    sc->dequeue(&rq, &late);
    assert(sc->pick_next(&rq) == &b);
    sc->dequeue(&rq, &b);
    sc->dequeue(&rq, &a);
    printf("PASS UINT32_MAX, late arrival and self-change at next scheduling point\n");
    printf("priority queue replay pass.\n");
    return 0;
}
