#ifdef P10_RCU
#include <rcu.h>
#include <proc.h>
#include <sync.h>

void
rcu_init(struct rcu_domain *d, void *initial, void (*dispose)(void *)) {
    assert(dispose != NULL);
    *d = (struct rcu_domain){.published = initial, .dispose = dispose};
    sem_init(&d->writers, 1);
    sem_init(&d->drained, 0);
}

void
rcu_read_lock(struct rcu_domain *d, struct rcu_read *r) {
    bool intr;
    local_intr_save(intr);
    assert(intr && r->domain == NULL);
    // Pin and load in the same interval: the slot always matches the pointer.
    unsigned slot = d->active;
    assert(d->readers[slot] != ~0U);
    d->readers[slot]++;
    *r = (struct rcu_read){d, current, slot, d->published};
    barrier();
    local_intr_restore(intr);
}

const void *
rcu_dereference(const struct rcu_read *r) {
    assert(r->domain != NULL && r->owner == current);
    return r->snapshot;
}

void
rcu_read_unlock(struct rcu_read *r) {
    bool intr;
    local_intr_save(intr);
    struct rcu_domain *d = r->domain;
    unsigned slot = r->slot;
    assert(intr && d != NULL && r->owner == current && d->readers[slot] > 0);
    barrier(); // Finish all uses of the snapshot before dropping the pin.
    *r = (struct rcu_read){0};
    bool last = --d->readers[slot] == 0 && slot != d->active;
    local_intr_restore(intr);
    if (last)
        up(&d->drained);
}

void
rcu_publish(struct rcu_domain *d, void *next) {
    assert((read_csr(sstatus) & SSTATUS_SIE) && d->writer != current);
    down(&d->writers); // Held through disposal; readers never need this permit.
    bool intr;
    local_intr_save(intr);
    unsigned old = d->active;
    assert(d->readers[old ^ 1] == 0 && d->drained.value == 0);
    assert(next == NULL || next != d->published);
    d->writer = current;
    d->retired = d->published;
    d->wait_old = d->readers[old] != 0;
    barrier(); // Publish only after initialization of the private copy.
    d->published = next;
    d->active = old ^ 1;
    local_intr_restore(intr);
}

void
rcu_synchronize(struct rcu_domain *d) {
    assert((read_csr(sstatus) & SSTATUS_SIE) && d->writer == current);
    // Use the decision made at publication. Even an early last exit must
    // have its one notification consumed before the slot can be reused.
    if (d->wait_old)
        down(&d->drained);
    barrier();
    assert(d->readers[d->active ^ 1] == 0);
    if (d->retired != NULL)
        d->dispose(d->retired);
    d->retired = NULL;
    d->wait_old = 0;
    d->writer = NULL;
    up(&d->writers);
}
#endif
