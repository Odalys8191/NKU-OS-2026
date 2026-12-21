#ifndef __KERN_SYNC_SYNC_WATCH_H__
#define __KERN_SYNC_SYNC_WATCH_H__

#include <wait.h>

// Single-hart kernel threads only. Objects and names must outlive all users.
struct watch_mutex {
    const char *name;
    struct proc_struct *owner;
    struct watch_mutex *next_held;
    wait_queue_t queue;
};

// A region observes occupancy independently of any lock protecting it.
struct watch_region {
    const char *name;
    struct proc_struct *inside;
    struct watch_region *next_inside;
};

void watch_mutex_init(struct watch_mutex *lock, const char *name);
int watch_acquire(struct watch_mutex *lock);
void watch_release(struct watch_mutex *lock);
void watch_enter(struct watch_region *region);
void watch_leave(struct watch_region *region);

// Process lifecycle hooks, called with interrupts masked.
void watch_cancel(struct proc_struct *proc);
void watch_thread_exit(void);
void check_watch(void);

#endif
