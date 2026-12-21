#ifdef P9_CASE
#include <sync_watch.h>
#include <proc.h>
#include <monitor.h>
#include <assert.h>
#include <error.h>
#include <stdio.h>

#if P9_CASE < 1 || P9_CASE > 4
#error "P9_CASE: 1 normal, 2 cycle, 3 recursive, 4 overlap"
#endif

static struct watch_mutex x, y;
static struct watch_region area = {.name = "CS"};
static semaphore_t a_ready, b_ready, requesting;
static monitor_t mt;

static int
start(int (*fn)(void *)) {
    int pid = kernel_thread(fn, NULL, 0);
    assert(pid > 0);
    return pid;
}

static void
join(int pid) {
    int status;
    assert(do_wait(pid, &status) == 0 && status == 0);
}

// up() makes a peer runnable. A kernel thread keeps the CPU until it blocks.
// Verify the actual queue and sleep state after the notification.
static struct proc_struct *
queued_on(struct watch_mutex *lock) {
    wait_t *w = wait_queue_first(&lock->queue);
    assert(w != NULL && w->proc->watch_wait != NULL);
    assert(w->proc->state == PROC_SLEEPING && w->proc->wait_state == WT_WATCH);
    return w->proc;
}

static int
ordered_a(void *arg) {
    assert(watch_acquire(&x) == 0 && watch_acquire(&y) == 0);
    watch_enter(&area);
    cprintf("[P9] A=T%d owns X,Y inside CS\n", current->pid);
    up(&a_ready);
    down(&b_ready);
    struct proc_struct *b = queued_on(&x);
    assert(x.owner == current && y.owner == current);
    watch_leave(&area);
    watch_release(&y);
    watch_release(&x);
    assert(x.owner == b && b->watch_wait == NULL && wait_queue_empty(&x.queue));
    cprintf("[P9] X handoff T%d -> T%d before resume\n", current->pid, b->pid);
    return 0;
}

static int
ordered_b(void *arg) {
    down(&a_ready);
    up(&b_ready);
    assert(watch_acquire(&x) == 0 && x.owner == current);
    assert(watch_acquire(&y) == 0 && y.owner == current);
    watch_enter(&area);
    cprintf("[P9] B=T%d owns X,Y inside CS\n", current->pid);
    watch_leave(&area);
    watch_release(&y);
    watch_release(&x);
    return 0;
}

static int
monitor_waiter(void *arg) {
    down(&mt.mutex);
    up(&a_ready);
    cond_wait(&mt.cv[0]);
    watch_enter(&area);
    assert(mt.next_count == 1 && mt.mutex.value == 0 && mt.cv[0].count == 0);
    cprintf("[P9] T%d resumed in monitor next_count=1\n", current->pid);
    watch_leave(&area);
    up(&mt.next);
    return 0;
}

static int
cancelled_waiter(void *arg) {
    up(&a_ready);
    assert(watch_acquire(&x) == -E_KILLED && current->watch_wait == NULL);
    cprintf("[P9] T%d cancelled before grant\n", current->pid);
    return 0;
}

static int
exiting_owner(void *arg) {
    assert(watch_acquire(&x) == 0);
    watch_enter(&area);
    up(&a_ready);
    down(&b_ready);
    assert(queued_on(&x) == initproc);
    cprintf("[P9] T%d exits holding X inside CS\n", current->pid);
    return 0; // exercise do_exit with an actual waiter
}

static void
normal(void) {
    int a = start(ordered_a);
    int b = start(ordered_b);
    join(a);
    join(b);
    assert(x.owner == NULL && y.owner == NULL && area.inside == NULL);

    monitor_init(&mt, 1);
    int waiter = start(monitor_waiter);
    down(&a_ready);
    down(&mt.mutex);
    assert(mt.cv[0].count == 1);
    cond_signal(&mt.cv[0]);
    watch_enter(&area);
    assert(mt.next_count == 0 && mt.cv[0].count == 0 && mt.mutex.value == 0);
    cprintf("[P9] signaler T%d resumed next_count=0\n", current->pid);
    watch_leave(&area);
    up(&mt.mutex);
    join(waiter);
    monitor_free(&mt, 1);

    assert(watch_acquire(&x) == 0);
    int victim = start(cancelled_waiter);
    down(&a_ready);
    assert(queued_on(&x)->pid == victim && do_kill(victim) == 0);
    assert(wait_queue_empty(&x.queue) && find_proc(victim)->watch_wait == NULL);
    watch_release(&x);
    assert(x.owner == NULL);
    join(victim);

    int owner = start(exiting_owner);
    down(&a_ready);
    up(&b_ready);
    assert(watch_acquire(&x) == 0 && x.owner == current && area.inside == NULL);
    watch_enter(&area);
    watch_leave(&area);
    watch_release(&x);
    join(owner);
    assert(!x.owner && !y.owner && !area.inside && !current->watch_held);
    assert(wait_queue_empty(&x.queue) && wait_queue_empty(&y.queue));
    cprintf("[P9] exit cleanup and handoff to T%d OK\n", current->pid);
    cprintf("[P9] normal PASS\n");
}

static int
cycle_a(void *arg) {
    assert(watch_acquire(&x) == 0);
    cprintf("[P9] A=T%d owns X\n", current->pid);
    up(&a_ready);
    down(&b_ready);
    up(&requesting);
    watch_acquire(&y);
    panic("cycle A unexpectedly returned");
}

static int
cycle_b(void *arg) {
    down(&a_ready);
    assert(watch_acquire(&y) == 0);
    cprintf("[P9] B=T%d owns Y\n", current->pid);
    up(&b_ready);
    down(&requesting);
    assert(queued_on(&y) == x.owner && y.owner == current);
    cprintf("[P9] A=T%d asleep on Y, B=T%d requests X\n", x.owner->pid, current->pid);
    watch_acquire(&x);
    panic("cycle B unexpectedly returned");
}

static int
recursive(void *arg) {
    assert(watch_acquire(&x) == 0);
    cprintf("[P9] T%d owns X and requests X again\n", current->pid);
    watch_acquire(&x);
    panic("recursive acquisition returned");
}

static int
overlap_a(void *arg) {
    watch_enter(&area);
    cprintf("[P9] A=T%d inside CS without lock\n", current->pid);
    up(&a_ready);
    down(&b_ready); // keep the interval open until B checks occupancy
    panic("unexpected CS exit");
}

static int
overlap_b(void *arg) {
    down(&a_ready);
    assert(area.inside != NULL && x.owner == NULL && y.owner == NULL);
    cprintf("[P9] B=T%d enters CS without lock while T%d inside\n",
            current->pid, area.inside->pid);
    watch_enter(&area);
    panic("overlap went undetected");
}

void
check_watch(void) {
    watch_mutex_init(&x, "X");
    watch_mutex_init(&y, "Y");
    sem_init(&a_ready, 0);
    sem_init(&b_ready, 0);
    sem_init(&requesting, 0);
    cprintf("[P9] case=%d\n", P9_CASE);
    switch (P9_CASE) {
    case 1:
        normal();
        return;
    case 2: {
        int a = start(cycle_a);
        start(cycle_b);
        join(a);
        break;
    }
    case 3:
        join(start(recursive));
        break;
    case 4: {
        int a = start(overlap_a);
        start(overlap_b);
        join(a);
        break;
    }
    }
    panic("expected detector stop");
}
#endif
