/* lab6 function3 2412566: real callbacks AND wakeup_proc/schedule, host-only
 * interrupt/context-switch stubs. uint64_t oracle never uses modular ordering.
 * ADMISSION_OLD runs the identical first event sequence on cc307f5 sources.
 */
#define __KERN_SYNC_SYNC_H__
static int irq_off;
#define local_intr_save(x) do { x = irq_off; irq_off = 1; } while (0)
#define local_intr_restore(x) do { irq_off = x; } while (0)
#include "../kern/schedule/default_sched_stride.c"
#define SCHED_CLASS stride_sched_class
#include "../kern/schedule/sched.c"
#include <string.h>
extern int printf(const char *, ...);
extern int vprintf(const char *, va_list);
extern void exit(int) __attribute__((noreturn));
struct proc_struct *idleproc, *initproc, *current;
static struct proc_struct idle, p[6];
static uint64_t key[6], v;
static unsigned failures, selections;

int cprintf(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); int n = vprintf(fmt, ap); va_end(ap); return n;
}
void __warn(const char *file, int line, const char *fmt, ...) {
    (void)file; (void)line; (void)fmt; failures++;
}
void __panic(const char *file, int line, const char *fmt, ...) {
    va_list ap; printf("FAIL %s:%d ", file, line);
    va_start(ap, fmt); vprintf(fmt, ap); va_end(ap); printf("\n"); exit(1);
}
void proc_run(struct proc_struct *next) { assert(irq_off); current = next; }
#define CHECK(c) do { if (!(c)) { printf("FAIL line=%d: %s\n", __LINE__, #c); failures++; } } while (0)

static unsigned tree(skew_heap_entry_t *n, skew_heap_entry_t *parent) {
    if (!n) return 0;
    CHECK(n->parent == parent);
    CHECK(le2proc(n, lab6_run_pool)->rq == rq);
    return 1 + tree(n->left, n) + tree(n->right, n);
}
static void check(void) {
    unsigned count = 0;
#ifndef ADMISSION_OLD
    CHECK(rq->lab6_stride_v == (uint32_t)v);
#endif
    for (unsigned i = 0; i < 6; i++) {
        if (p[i].state == PROC_RUNNABLE) {
            CHECK(key[i] >= v && key[i] - v <= BIG_STRIDE);
            CHECK(p[i].lab6_stride == (uint32_t)key[i]);
            if (&p[i] != current) { count++; CHECK(p[i].rq == rq); }
            else CHECK(p[i].rq == NULL);
        } else CHECK(p[i].rq == NULL);
    }
    CHECK(count == rq->proc_num);
    CHECK(tree(rq->lab6_run_pool, NULL) == count);
}
static void reset(void) {
    memset(p, 0, sizeof(p)); memset(key, 0, sizeof(key));
    memset(&idle, 0, sizeof(idle)); idle.state = PROC_RUNNABLE;
    idleproc = current = &idle; v = 0; sched_init();
    for (unsigned i=0; i<6; i++) { p[i].pid = 100+i; p[i].lab6_priority = 1; }
    check();
}
static void arrive(unsigned i) {
    CHECK(p[i].state == PROC_UNINIT || p[i].state == PROC_SLEEPING);
    uint32_t old = p[i].lab6_stride;
    key[i] = v;
    wakeup_proc(&p[i]);
    printf("ENTRY pid=%d old=%u expected=%u actual=%u logical_V=%llu\n",
           p[i].pid, old, (uint32_t)v, p[i].lab6_stride, (unsigned long long)v);
    check();
}
static void choose(void) {
    uint64_t minimum = ~(uint64_t)0;
    for (unsigned i=0; i<6; i++)
        if (p[i].state == PROC_RUNNABLE && key[i] < minimum) minimum = key[i];
    schedule();
    if (minimum == ~(uint64_t)0) { CHECK(current == idleproc); check(); return; }
    unsigned i = current - p;
    assert(i < 6);
    CHECK(key[i] == minimum); /* any tied minimum is valid */
    v = minimum;
    uint64_t w = p[i].lab6_priority ? p[i].lab6_priority : 1;
    uint64_t step = 2147483647ULL / w;
    key[i] += step ? step : 1;
    selections++;
    check();
}
int main(void) {
    reset(); arrive(0); choose(); choose();
    /* V=BIG_STRIDE, current detached and heap empty; a fork must use V. */
    CHECK(rq->proc_num == 0); arrive(1); choose();
#ifdef ADMISSION_OLD
    printf("OLD regression failures=%u (nonzero required)\n", failures);
    return failures ? 1 : 0;
#endif
    printf("PASS new task after baseline advances, empty heap with running current\n");
    reset(); arrive(0); choose();
    p[0].state = PROC_SLEEPING; choose(); /* empty pick preserves V */
    arrive(1); choose();
    for (unsigned i=0; i<9; i++) choose();
    CHECK(v > 0x80000000ULL); /* sleeper's stale key is > half a circle behind */
    arrive(0); choose();
    for (unsigned i=0; i<32; i++) choose();
    CHECK(v > 0xffffffffULL);
    printf("PASS sleep beyond half circle, repeated UINT32 wrap, tied minima\n");
    /* Both paths execute real schedule(), which must preserve the charged key. */
    uint32_t saved = current->lab6_stride;
    while (current->time_slice > 0) sched_class_proc_tick(current);
    CHECK(current->need_resched && current->lab6_stride == saved);
    choose();
    saved = current->lab6_stride; int slice = current->time_slice;
    current->need_resched = 1; /* do_yield's request; schedule does the requeue */
    CHECK(current->lab6_stride == saved); choose();
    CHECK(slice > 0);
    printf("PASS expiry and yield preserve accumulated keys and remaining slices\n");
    /* Changing weight must affect the next charge only. */
    current->lab6_priority = 0xffffffffU;
    for (unsigned i=0; i<12; i++) choose();
    current->lab6_priority = 0;
    for (unsigned i=0; i<12; i++) choose();
    for (unsigned i=0; i<6; i++) if (p[i].state == PROC_RUNNABLE && &p[i] != current) {
        stride_dequeue(rq, &p[i]); p[i].state = PROC_SLEEPING;
    }
    current->state = PROC_SLEEPING; choose(); choose();
    arrive(2); choose();
    printf("PASS weight change, zero/max weights, last removal and empty V retention\n");
    printf("RESULT selections=%u failures=%u\n", selections, failures);
    return failures ? 1 : 0;
}
