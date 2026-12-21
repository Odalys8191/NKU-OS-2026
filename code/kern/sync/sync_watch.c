#ifdef P9_CASE
#include <sync_watch.h>
#include <proc.h>
#include <sync.h>
#include <error.h>
#include <stdio.h>
#include <kmonitor.h>

struct watch_request {
    struct watch_mutex *lock;
    wait_t wait;
};

struct edge {
    int from, to;
    const char *name;
    const void *resource;
};

// One hart, no kernel preemption and no detector calls from interrupt handlers.
// Keep a full chain off the kernel stack. Only immutable names survive by reference.
static struct edge path[MAX_PROCESS];

static __noreturn void
debug_fault(const char *reason, int count) {
    assert(current->state == PROC_RUNNABLE && (read_csr(sstatus) & SSTATUS_SIE));
    cprintf("[watch] FAULT %s T%d runnable SIE=1\n", reason, current->pid);
    for (int i = 0; i < count; i++) {
        struct edge *e = &path[i];
        cprintf("[watch] T%d -> %s@%p -> T%d\n", e->from, e->name, e->resource, e->to);
    }
    for (;;)
        kmonitor(NULL);
}

// The first edge is prospective. Every other edge belongs to a queued thread.
// The existing graph is acyclic because a closing edge is never installed.
static int
cycle_length(struct watch_mutex *lock) {
    struct proc_struct *p = current;
    for (int n = 0; n < MAX_PROCESS; n++) {
        struct proc_struct *owner = lock->owner;
        path[n] = (struct edge){p->pid, owner->pid, lock->name, lock};
        if (owner == current)
            return n + 1;
        if (owner->watch_wait == NULL)
            return 0;
        p = owner;
        lock = p->watch_wait->lock;
    }
    panic("invalid watch graph");
}

void
watch_mutex_init(struct watch_mutex *lock, const char *name) {
    *lock = (struct watch_mutex){.name = name};
    wait_queue_init(&lock->queue);
}

static void
grant(struct watch_mutex *lock, struct proc_struct *owner) {
    lock->owner = owner;
    lock->next_held = owner->watch_held;
    owner->watch_held = lock;
}

int
watch_acquire(struct watch_mutex *lock) {
    bool intr;
    local_intr_save(intr);
    assert(intr && current->watch_wait == NULL);
    if (current->flags & PF_EXITING) {
        local_intr_restore(intr);
        return -E_KILLED;
    }
    if (lock->owner == NULL) {
        grant(lock, current);
        local_intr_restore(intr);
        return 0;
    }

    int n = cycle_length(lock);
    if (n) {
        local_intr_restore(intr);
        debug_fault(n == 1 ? "recursive-lock" : "circular-wait", n);
    }

    struct watch_request req = {.lock = lock};
    struct watch_mutex *held = current->watch_held;
    int owner = lock->owner->pid;
    current->watch_wait = &req;
    wait_current_set(&lock->queue, &req.wait, WT_WATCH);
    local_intr_restore(intr);

    if (held != NULL)
        cprintf("[watch] risk hold-and-wait T%d holds %s requests %s (no cycle)\n",
                current->pid, held->name, lock->name);
    cprintf("[watch] queued T%d -> %s@%p -> T%d\n",
            current->pid, lock->name, lock, owner);
    schedule();

    local_intr_save(intr);
    // Both handoff and cancellation unlink before waking the thread.
    assert(current->watch_wait == NULL && !wait_in_queue(&req.wait));
    bool granted = req.wait.wakeup_flags == WT_WATCH;
    assert(!granted || lock->owner == current);
    local_intr_restore(intr);
    return granted ? 0 : -E_KILLED;
}

void
watch_cancel(struct proc_struct *proc) {
    struct watch_request *req = proc->watch_wait;
    assert(req != NULL && proc->wait_state == WT_WATCH);
    wait_queue_del(&req->lock->queue, &req->wait);
    proc->watch_wait = NULL;
    // wait_init left WT_INTERRUPTED in wakeup_flags. do_kill wakes proc next.
}

void
watch_release(struct watch_mutex *lock) {
    bool intr;
    local_intr_save(intr);
    assert(lock->owner == current);
    struct watch_mutex **link = &current->watch_held;
    while (*link != lock)
        link = &(*link)->next_held;
    *link = lock->next_held;
    lock->next_held = NULL;
    lock->owner = NULL;

    wait_t *w = wait_queue_first(&lock->queue);
    if (w != NULL) {
        assert(w->proc->watch_wait->lock == lock);
        w->proc->watch_wait = NULL;
        grant(lock, w->proc);
        wakeup_wait(&lock->queue, w, WT_WATCH, 1);
    }
    local_intr_restore(intr);
}

void
watch_enter(struct watch_region *region) {
    bool intr;
    local_intr_save(intr);
    assert(intr);
    struct proc_struct *inside = region->inside;
    if (inside != NULL) {
        path[0] = (struct edge){current->pid, inside->pid, region->name, region};
        local_intr_restore(intr);
        debug_fault(inside == current ? "recursive-region" : "region-overlap", 1);
    }
    region->inside = current;
    region->next_inside = current->watch_inside;
    current->watch_inside = region;
    local_intr_restore(intr);
}

void
watch_leave(struct watch_region *region) {
    bool intr;
    local_intr_save(intr);
    assert(region->inside == current);
    struct watch_region **link = &current->watch_inside;
    while (*link != region)
        link = &(*link)->next_inside;
    *link = region->next_inside;
    region->next_inside = NULL;
    region->inside = NULL;
    local_intr_restore(intr);
}

void
watch_thread_exit(void) {
    assert(current->watch_wait == NULL);
    while (current->watch_inside != NULL)
        watch_leave(current->watch_inside);
    while (current->watch_held != NULL)
        watch_release(current->watch_held);
}
#endif
