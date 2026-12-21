#ifndef __KERN_SYNC_RCU_H__
#define __KERN_SYNC_RCU_H__

#include <sem.h>

// One published immutable object per domain, single-hart kernel threads only.
struct rcu_domain {
    void *published, *retired;
    unsigned active, readers[2];
    semaphore_t writers, drained;
    struct proc_struct *writer;
    bool wait_old;
    void (*dispose)(void *);
};

// Zero-initialize one token per read interval. Never copy a live token.
struct rcu_read {
    struct rcu_domain *domain;
    struct proc_struct *owner;
    unsigned slot;
    const void *snapshot;
};

void rcu_init(struct rcu_domain *d, void *initial, void (*dispose)(void *));
void rcu_read_lock(struct rcu_domain *d, struct rcu_read *r);
const void *rcu_dereference(const struct rcu_read *r);
void rcu_read_unlock(struct rcu_read *r);

// Pair in the same thread, outside this domain's read intervals.
// Publish transfers ownership. NULL removes the current object.
void rcu_publish(struct rcu_domain *d, void *next);
void rcu_synchronize(struct rcu_domain *d);

void check_rcu(void);

#endif
