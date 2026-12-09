#ifndef __KERN_SCHEDULE_SCHED_BURST_H__
#define __KERN_SCHEDULE_SCHED_BURST_H__

#include <proc.h>

void burst_init(struct run_queue *rq);
void burst_enqueue(struct run_queue *rq, struct proc_struct *proc);
void burst_dequeue(struct run_queue *rq, struct proc_struct *proc);
void burst_tick(struct run_queue *rq, struct proc_struct *proc);
uint32_t burst_service(const struct proc_struct *proc);
size_t burst_ready_since(const struct proc_struct *proc);

#endif
