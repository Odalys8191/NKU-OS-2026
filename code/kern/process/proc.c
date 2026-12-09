#include <proc.h>
#include <kmalloc.h>
#include <string.h>
#include <sync.h>
#include <pmm.h>
#include <error.h>
#include <sched.h>
#include <elf.h>
#include <vmm.h>
#include <trap.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <kmonitor.h>
#include <clock.h>

/* ------------- process/thread mechanism design&implementation -------------
(an simplified Linux process/thread mechanism )
introduction:
  ucore implements a simple process/thread mechanism. process contains the independent memory sapce, at least one threads
for execution, the kernel data(for management), processor state (for context switch), files(in lab6), etc. ucore needs to
manage all these details efficiently. In ucore, a thread is just a special kind of process(share process's memory).
------------------------------
process state       :     meaning               -- reason
    PROC_UNINIT     :   uninitialized           -- alloc_proc
    PROC_SLEEPING   :   sleeping                -- try_free_pages, do_wait, do_sleep
    PROC_RUNNABLE   :   runnable(maybe running) -- proc_init, wakeup_proc,
    PROC_ZOMBIE     :   almost dead             -- do_exit

-----------------------------
process state changing:

  alloc_proc                                 RUNNING
      +                                   +--<----<--+
      +                                   + proc_run +
      V                                   +-->---->--+
PROC_UNINIT -- proc_init/wakeup_proc --> PROC_RUNNABLE -- try_free_pages/do_wait/do_sleep --> PROC_SLEEPING --
                                           A      +                                                           +
                                           |      +--- do_exit --> PROC_ZOMBIE                                +
                                           +                                                                  +
                                           -----------------------wakeup_proc----------------------------------
-----------------------------
process relations
parent:           proc->parent  (proc is children)
children:         proc->cptr    (proc is parent)
older sibling:    proc->optr    (proc is younger sibling)
younger sibling:  proc->yptr    (proc is older sibling)
-----------------------------
related syscall for process:
SYS_exit        : process exit,                           -->do_exit
SYS_fork        : create child process, dup mm            -->do_fork-->wakeup_proc
SYS_wait        : wait process                            -->do_wait
SYS_exec        : after fork, process execute a program   -->load a program and refresh the mm
SYS_clone       : create child thread                     -->do_fork-->wakeup_proc
SYS_yield       : process flag itself need resecheduling, -- proc->need_sched=1, then scheduler will rescheule this process
SYS_sleep       : process sleep                           -->do_sleep
SYS_kill        : kill process                            -->do_kill-->proc->flags |= PF_EXITING
                                                                 -->wakeup_proc-->do_wait-->do_exit
SYS_getpid      : get the process's pid

*/

// the process set's list
list_entry_t proc_list;

#define HASH_SHIFT 10
#define HASH_LIST_SIZE (1 << HASH_SHIFT)
#define pid_hashfn(x) (hash32(x, HASH_SHIFT))

// has list for process set based on pid
static list_entry_t hash_list[HASH_LIST_SIZE];

// idle proc
struct proc_struct *idleproc = NULL;
// init proc
struct proc_struct *initproc = NULL;
// current proc
struct proc_struct *current = NULL;

static int nr_process = 0;

void kernel_thread_entry(void);
void forkrets(struct trapframe *tf);
void switch_to(struct context *from, struct context *to);

//lab4 2412266: 迁移基础实现；Lab5 模块二、三的负责人分别更新对应标记处的函数。
static int init_main(void *arg);
static int setup_kstack(struct proc_struct *proc);
static void put_kstack(struct proc_struct *proc);
static int get_pid(void);
static void hash_proc(struct proc_struct *proc);
static void forkret(void);

//lab4 2412266: 迁移 PCB 基础实现；Lab5 模块二的更新由成员 B 负责。
//lab5 function2 2412103 更新 alloc_proc
//lab6 function1-1 2412266 update alloc_proc
static struct proc_struct *
alloc_proc(void)
{
    struct proc_struct *proc = kmalloc(sizeof(struct proc_struct));
    if (proc == NULL)
    {
        return NULL;
    }

    memset(proc, 0, sizeof(*proc));
    proc->state = PROC_UNINIT;
    proc->pid = -1;
    proc->runs = 0;
    proc->kstack = 0;
    proc->need_resched = 0;
    proc->parent = NULL;
    proc->mm = NULL;
    memset(&proc->context, 0, sizeof(proc->context));
    proc->tf = NULL;
    proc->pgdir = boot_pgdir_pa;
    proc->flags = 0;
    memset(proc->name, 0, sizeof(proc->name));
    list_init(&proc->list_link);
    list_init(&proc->hash_link);
    // 新进程尚未退出、等待或接入亲属链表。
    proc->exit_code = 0;
    proc->wait_state = 0;
    proc->cptr = proc->yptr = proc->optr = NULL;
    // lab6 2412266: detached scheduling nodes; do_fork publishes via wakeup_proc.
    proc->rq = NULL;
    list_init(&proc->run_link);
    proc->time_slice = 0;
    skew_heap_init(&proc->lab6_run_pool);
    proc->lab6_stride = 0;
    proc->lab6_priority = 1;
    return proc;
}

//lab4 2412266: 迁移地址空间与执行上下文切换逻辑。
void
proc_run(struct proc_struct *proc)
{
    //先确定旧进程和新进程
    if (proc == current)
    {
        return;
    }

    //随后关闭本地中断，保护切换过程
    bool intr_flag;
    local_intr_save(intr_flag);
    struct proc_struct *prev = current;
    current = proc;//只是修改内核中的记录，还没有完成 CPU 执行现场的切换

    //切换地址空间：更新 satp
    uintptr_t satp = ((uintptr_t)SATP_MODE_SV39 << 60) |
                     ((proc->pgdir >> RISCV_PGSHIFT) & SATP64_PPN);
    write_csr(satp, satp);//告诉 CPU，后续地址翻译使用新进程的页表。
    flush_tlb();
    switch_to(&prev->context, &proc->context);//再切换执行现场

    // 恢复执行本次调用时，同时恢复该线程保存的中断状态。
    local_intr_restore(intr_flag);
}

//lab4 2412266: 迁移空闲进程的调度循环。
void
cpu_idle(void)
{
    while (1)
    {
        if (current->need_resched)
        {
            schedule();
        }
    }
}

//lab4 2412266: 迁移内核线程基础实现；Lab5 的更新由成员 B 负责。
//lab5 function2 2412103 更新 kernel_thread
int
kernel_thread(int (*fn)(void *), void *arg, uint32_t clone_flags)
{
    struct trapframe tf;

    if (fn == NULL)
    {
        return -E_INVAL;
    }

    memset(&tf, 0, sizeof(tf));
    asm volatile("mv %0, gp" : "=r"(tf.gpr.gp));
    asm volatile("mv %0, tp" : "=r"(tf.gpr.tp));
    // 入口汇编从 s0、s1 取出函数和参数。
    tf.gpr.s0 = (uintptr_t)fn;
    tf.gpr.s1 = (uintptr_t)arg;
    tf.status = read_csr(sstatus);
    tf.status &= ~SSTATUS_SIE;
    tf.status |= SSTATUS_SPP | SSTATUS_SPIE;
    tf.epc = (uintptr_t)kernel_thread_entry;
    return do_fork(clone_flags | CLONE_VM, 0, &tf);
}

//lab4 2412266: 迁移初始陷阱帧和上下文的构造逻辑。
static void
copy_thread(struct proc_struct *proc, uintptr_t stack, struct trapframe *tf)
{
    uintptr_t kstack_top;

    assert(proc != NULL && proc->kstack != 0 && tf != NULL);
    kstack_top = proc->kstack + KSTACKSIZE;
    proc->tf = (struct trapframe *)(kstack_top - sizeof(struct trapframe));
    memcpy(proc->tf, tf, sizeof(struct trapframe));
    proc->tf->gpr.a0 = 0;
    proc->tf->gpr.sp = (stack == 0)
                           ? (uintptr_t)proc->tf
                           : (stack & ~((uintptr_t)16 - 1));

    assert((proc->tf->gpr.sp & 0xF) == 0);
    proc->context.ra = (uintptr_t)forkret;
    proc->context.sp = (uintptr_t)proc->tf;
}





// set_proc_name - set the name of proc
char *
set_proc_name(struct proc_struct *proc, const char *name)
{
    memset(proc->name, 0, sizeof(proc->name));
    for (size_t i = 0; i < PROC_NAME_LEN && name[i]; i++) proc->name[i] = name[i];
    return proc->name;
}

// get_proc_name - get the name of proc
char *
get_proc_name(struct proc_struct *proc)
{
    static char name[PROC_NAME_LEN + 1];
    memset(name, 0, sizeof(name));
    return memcpy(name, proc->name, PROC_NAME_LEN);
}

// set_links - set the relation links of process
static void
set_links(struct proc_struct *proc)
{
    list_add(&proc_list, &(proc->list_link));
    proc->yptr = NULL;
    if ((proc->optr = proc->parent->cptr) != NULL)
    {
        proc->optr->yptr = proc;
    }
    proc->parent->cptr = proc;
    nr_process++;
}

// remove_links - clean the relation links of process
static void
remove_links(struct proc_struct *proc)
{
    list_del(&(proc->list_link));
    if (proc->optr != NULL)
    {
        proc->optr->yptr = proc->yptr;
    }
    if (proc->yptr != NULL)
    {
        proc->yptr->optr = proc->optr;
    }
    else
    {
        proc->parent->cptr = proc->optr;
    }
    nr_process--;
}

// get_pid - alloc a unique pid for process
static int
get_pid(void)
{
    static_assert(MAX_PID > MAX_PROCESS);
    struct proc_struct *proc;
    list_entry_t *list = &proc_list, *le;
    static int next_safe = MAX_PID, last_pid = MAX_PID;
    if (++last_pid >= MAX_PID)
    {
        last_pid = 1;
        goto inside;
    }
    if (last_pid >= next_safe)
    {
    inside:
        next_safe = MAX_PID;
    repeat:
        le = list;
        while ((le = list_next(le)) != list)
        {
            proc = le2proc(le, list_link);
            if (proc->pid == last_pid)
            {
                if (++last_pid >= next_safe)
                {
                    if (last_pid >= MAX_PID)
                    {
                        last_pid = 1;
                    }
                    next_safe = MAX_PID;
                    goto repeat;
                }
            }
            else if (proc->pid > last_pid && next_safe > proc->pid)
            {
                next_safe = proc->pid;
            }
        }
    }
    return last_pid;
}






// forkret -- the first kernel entry point of a new thread/process
// NOTE: the addr of forkret is setted in copy_thread function
//       after switch_to, the current proc will execute here.
static void
forkret(void)
{
    forkrets(current->tf);
}

// hash_proc - add proc into proc hash_list
static void
hash_proc(struct proc_struct *proc)
{
    list_add(hash_list + pid_hashfn(proc->pid), &(proc->hash_link));
}

// unhash_proc - delete proc from proc hash_list
static void
unhash_proc(struct proc_struct *proc)
{
    list_del(&(proc->hash_link));
}

// find_proc - find proc frome proc hash_list according to pid
struct proc_struct *
find_proc(int pid)
{
    if (0 < pid && pid < MAX_PID)
    {
        list_entry_t *list = hash_list + pid_hashfn(pid), *le = list;
        while ((le = list_next(le)) != list)
        {
            struct proc_struct *proc = le2proc(le, hash_link);
            if (proc->pid == pid)
            {
                return proc;
            }
        }
    }
    return NULL;
}



// setup_kstack - alloc pages with size KSTACKPAGE as process kernel stack
static int
setup_kstack(struct proc_struct *proc)
{
    struct Page *page = alloc_pages(KSTACKPAGE);
    if (page != NULL)
    {
        proc->kstack = (uintptr_t)page2kva(page);
        return 0;
    }
    return -E_NO_MEM;
}

// put_kstack - free the memory space of process kernel stack
static void
put_kstack(struct proc_struct *proc)
{
    free_pages(kva2page((void *)(proc->kstack)), KSTACKPAGE);
}

// setup_pgdir - alloc one page as PDT
static int
setup_pgdir(struct mm_struct *mm)
{
    struct Page *page;
    if ((page = alloc_page()) == NULL)
    {
        return -E_NO_MEM;
    }
    pde_t *pgdir = page2kva(page);
    memcpy(pgdir, boot_pgdir_va, PGSIZE);

    mm->pgdir = pgdir;
    return 0;
}

// put_pgdir - free the memory space of PDT
static void
put_pgdir(struct mm_struct *mm)
{
    free_page(kva2page(mm->pgdir));
}

//lab5 function3 2412566 更新 copy_mm
// 成员 C（2412566）：普通 fork 实现。
static int
copy_mm(uint32_t clone_flags, struct proc_struct *proc)
{
    assert(proc != NULL && current != NULL);

    struct mm_struct *oldmm = current->mm, *mm;
    int ret;
    proc->mm = NULL;
    proc->pgdir = boot_pgdir_pa;
    if (oldmm == NULL)
    {
        return 0;
    }
    if (clone_flags & CLONE_VM)
    {
        mm = oldmm;
    }
    else
    {
        if ((mm = mm_create()) == NULL)
        {
            return -E_NO_MEM;
        }
        if ((ret = setup_pgdir(mm)) != 0)
        {
            mm_destroy(mm);
            return ret;
        }
        lock_mm(oldmm);
        /* lab5 扩展练习：私有地址空间 fork 先共享页面，首次写入时再分离。 */
#ifdef LAB5_EAGER_FORK
        ret = dup_mmap(mm, oldmm);
#else
        ret = dup_mmap_cow(mm, oldmm);
#endif
        unlock_mm(oldmm);
        if (ret != 0)
        {
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
            return ret;
        }
    }
    mm_count_inc(mm);
    proc->mm = mm;
    proc->pgdir = PADDR(mm->pgdir);
    return 0;
}



//lab5 function2 2412103


//lab5 function3 2412566
// 成员 C：先完成子进程的私有初始化，再在关中断状态下一次性接入进程管理结构。
int
do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)
{
    struct proc_struct *proc;
    bool intr_flag;
    int ret;

    if (current == NULL || tf == NULL)
    {
        return -E_INVAL;
    }

    local_intr_save(intr_flag);
    if (nr_process >= MAX_PROCESS)
    {
        local_intr_restore(intr_flag);
        return -E_NO_FREE_PROC;
    }
    local_intr_restore(intr_flag);

    proc = alloc_proc();
    if (proc == NULL)
    {
        return -E_NO_MEM;
    }
    proc->parent = current;

    if ((ret = setup_kstack(proc)) != 0)
    {
        goto failed;
    }
    if ((ret = copy_mm(clone_flags, proc)) != 0)
    {
        goto failed;
    }
    copy_thread(proc, stack, tf);
    if (current->mm != NULL)
    {
        /* sys_fork 提供有效的用户栈指针 sp，直接保留，不进行对齐取整。 */
        proc->tf->gpr.sp = stack;
    }

    /* 在同一临界区内检查进程数量上限，并将完成初始化的 PCB 接入管理结构。 */
    local_intr_save(intr_flag);
    if (nr_process >= MAX_PROCESS)
    {
        local_intr_restore(intr_flag);
        ret = -E_NO_FREE_PROC;
        goto failed;
    }
    proc->pid = get_pid();
    hash_proc(proc);
    set_links(proc);
    wakeup_proc(proc);
    local_intr_restore(intr_flag);
    return proc->pid;

failed:
    if (proc->mm != NULL)
    {
        struct mm_struct *mm = proc->mm;
        proc->mm = NULL;
        proc->pgdir = boot_pgdir_pa;
        if (mm_count_dec(mm) == 0)
        {
            exit_mmap(mm);
            put_pgdir(mm);
            mm_destroy(mm);
        }
    }
    if (proc->kstack != 0)
    {
        put_kstack(proc);
    }
    kfree(proc);
    return ret;
}


//lab5 function4 2412266
//真正执行进程退出、让出 CPU、终止进程等操作

//用户请求退出，并提供退出码
//→ sys_exit() 取出退出码
//→ do_exit(error_code) 结束当前进程
int do_exit(int error_code)
{
#ifdef LAB6_SCHED_STATS
    if (current != NULL && current->mm != NULL)
        cprintf("SCHEDSTAT pid=%d arrival=%lu first=%lu finish=%lu cpu=%lu wait=%lu switches=%lu\n",
                current->pid, current->sched_arrival, current->sched_first,
                ticks, current->sched_cpu, current->sched_wait, current->sched_switches);
#endif
    //首先保护两个不能退出的进程
    if (current == idleproc || current == initproc)
        panic("do_exit: idle/init must not exit");

    bool intr_flag;
    local_intr_save(intr_flag);

    //取得当前进程的地址空间
    struct mm_struct *mm = current->mm;
    if (mm != NULL) {
        // 释放用户页表前，先切换到内核页表。
        write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                        (boot_pgdir_pa >> RISCV_PGSHIFT));
        flush_tlb();

        //新 PCB
        current->mm = NULL;
        current->pgdir = boot_pgdir_pa;
        assert(mm_count(mm) > 0);
        if (mm_count_dec(mm) == 0) {
            exit_mmap(mm);//撤销用户映射
            put_pgdir(mm);//释放根页表
            mm_destroy(mm);//释放 mm 结构和VMA 等管理信息
        }
    }


    //地址空间处理完，再记录退出状态
    current->exit_code = error_code;
    current->state = PROC_ZOMBIE;
    current->wait_state = 0;

    
    //父进程执行 do_wait
    //唤醒正在等待自己的父进程
    struct proc_struct *parent = current->parent;
    if (parent != NULL && parent->wait_state == WT_CHILD)
        wakeup_proc(parent);

    // 将所有子进程交给 init 托管，并维护双向兄弟关系。
    while (current->cptr != NULL) {
        struct proc_struct *child = current->cptr;
        current->cptr = child->optr;
        if (current->cptr != NULL) current->cptr->yptr = NULL;
        child->parent = initproc;
        child->yptr = NULL;
        child->optr = initproc->cptr;
        if (child->optr != NULL) child->optr->yptr = child;
        initproc->cptr = child;


        if (child->state == PROC_ZOMBIE && initproc->wait_state == WT_CHILD)
            wakeup_proc(initproc);
    }
    // 当前 PCB 和仍在使用的内核栈由 wait 回收，不能在 exit 中释放。
    schedule();
    local_intr_restore(intr_flag);
    panic("do_exit: zombie resumed");
}




//当前进程请求重新调度。
int do_yield(void)
{
    current->need_resched = 1;//在当前进程的记录里做一个标记：这个进程请求重新调度。
    return 0;
}


//给目标进程设置退出标记，让它之后结束自己。
int do_kill(int pid)
{
    //关闭中断，根据 PID 找到目标进程
    bool intr_flag;
    local_intr_save(intr_flag);
    struct proc_struct *proc = find_proc(pid);
    int ret = -E_INVAL;

    //判断这个进程能不能被 kill
    if (proc != NULL && proc != idleproc && proc != initproc &&
        proc->state != PROC_ZOMBIE && !(proc->flags & PF_EXITING)) {
        proc->flags |= PF_EXITING;

        //如果目标处于可中断的睡眠，就唤醒它
        if (proc->wait_state & WT_INTERRUPTED) wakeup_proc(proc);
        ret = 0;
    }
    local_intr_restore(intr_flag);
    return ret;
}


#define __KERNEL_EXECVE(name, binary, size) ({           \
    cprintf("kernel_execve: pid = %d, name = \"%s\".\n", \
            current->pid, name);                         \
    kernel_execve(name, binary, (size_t)(size));         \
})

#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})

#define __KERNEL_EXECVE2(x, xstart, xsize) ({   \
    extern unsigned char xstart[], xsize[];     \
    __KERNEL_EXECVE(#x, xstart, (size_t)xsize); \
})

#define KERNEL_EXECVE2(x, xstart, xsize) __KERNEL_EXECVE2(x, xstart, xsize)


//lab5 function2 2412103
static int
kernel_execve(const char *name, unsigned char *binary, size_t size)
{
    size_t len = strlen(name);
    register uintptr_t a0 asm("a0") = SYS_exec;
    register uintptr_t a1 asm("a1") = (uintptr_t)name;
    register uintptr_t a2 asm("a2") = len;
    register uintptr_t a3 asm("a3") = (uintptr_t)binary;
    register uintptr_t a4 asm("a4") = size;

    // S 态 ecall 用于 SBI，内核 exec 通过断点进入本地分发。
    asm volatile(".option push\n.option norvc\nebreak\n.option pop"
                 : "+r"(a0) : "r"(a1), "r"(a2), "r"(a3), "r"(a4) : "memory");
    return (int)a0;
}

static bool
exec_read(void *dst, const void *src, size_t len)
{
    struct mm_struct *mm = current->mm;
    if (len == 0)
        return 1;
    if (!user_mem_check(mm, (uintptr_t)src, len, 0))
        return 0;
    if (mm == NULL)
        return copy_from_user(NULL, dst, src, len, 0);

    // 通过物理页别名读取，缺页或不可读映射直接返回错误。
    uintptr_t addr = (uintptr_t)src;
    while (len != 0) {
        size_t chunk = PGSIZE - (addr % PGSIZE);
        if (chunk > len)
            chunk = len;
        pte_t *pte = get_pte(mm->pgdir, addr, 0);
        if (pte == NULL || (*pte & (PTE_V | PTE_U | PTE_R)) != (PTE_V | PTE_U | PTE_R))
            return 0;
        memcpy(dst, (char *)page2kva(pte2page(*pte)) + addr % PGSIZE, chunk);
        addr += chunk;
        dst = (char *)dst + chunk;
        len -= chunk;
    }
    return 1;
}

static int
load_icode(unsigned char *binary, size_t size)
{
    struct elfhdr elf;
    if (size < sizeof(elf))
        return -E_INVAL_ELF;
    if (!exec_read(&elf, binary, sizeof(elf)))
        return -E_INVAL;
    // ELF64、小端、当前 ELF 版本、RISC-V 可执行文件。
    if (elf.e_magic != ELF_MAGIC || elf.e_elf[0] != 2 ||
        elf.e_elf[1] != 1 || elf.e_elf[2] != 1 || elf.e_type != 2 ||
        elf.e_machine != 243 || elf.e_version != 1 ||
        elf.e_ehsize != sizeof(elf) || elf.e_phentsize != sizeof(struct proghdr) ||
        elf.e_phoff > size || elf.e_phnum > (size - elf.e_phoff) / sizeof(struct proghdr))
        return -E_INVAL_ELF;

    struct mm_struct *mm = mm_create();
    if (mm == NULL)
        return -E_NO_MEM;
    int ret = setup_pgdir(mm);
    if (ret != 0)
        goto destroy_mm;

    const uintptr_t stack_bottom = USTACKTOP - USTACKSIZE;
    bool entry_valid = 0;
    for (size_t i = 0; i < elf.e_phnum; i++) {
        struct proghdr ph;
        ret = -E_INVAL_ELF;
        if (!exec_read(&ph, binary + elf.e_phoff + i * sizeof(ph), sizeof(ph))) {
            ret = -E_INVAL;
            goto destroy_pgdir;
        }
        if (ph.p_type != ELF_PT_LOAD)
            continue;
        if (ph.p_filesz > ph.p_memsz || ph.p_offset > size ||
            ph.p_filesz > size - ph.p_offset)
            goto destroy_pgdir;
        if (ph.p_memsz == 0)
            continue;
        if (ph.p_va < USERBASE || ph.p_va >= stack_bottom ||
            ph.p_memsz > stack_bottom - ph.p_va)
            goto destroy_pgdir;

        uintptr_t end = ph.p_va + ph.p_memsz;
        uintptr_t start_page = ROUNDDOWN(ph.p_va, PGSIZE);
        uintptr_t end_page = ROUNDUP(end, PGSIZE);
        // mm_map 的插入路径要求页对齐后的区间互不重叠。
        list_entry_t *head = &mm->mmap_list;
        for (list_entry_t *le = list_next(head); le != head; le = list_next(le)) {
            struct vma_struct *vma = le2vma(le, list_link);
            if (start_page < vma->vm_end && vma->vm_start < end_page)
                goto destroy_pgdir;
        }

        uint32_t vm_flags = 0, perm = PTE_U;
        if (ph.p_flags & ELF_PF_R) {
            vm_flags |= VM_READ;
            perm |= PTE_R;
        }
        if (ph.p_flags & ELF_PF_W) {
            vm_flags |= VM_WRITE;
            perm |= PTE_W | PTE_R;
        }
        if (ph.p_flags & ELF_PF_X) {
            vm_flags |= VM_EXEC;
            perm |= PTE_X;
            if (ph.p_va <= elf.e_entry && elf.e_entry < end)
                entry_valid = 1;
        }
        if (vm_flags == 0)
            goto destroy_pgdir;
        ret = mm_map(mm, ph.p_va, ph.p_memsz, vm_flags, NULL);
        if (ret != 0)
            goto destroy_pgdir;

        uintptr_t file_end = ph.p_va + ph.p_filesz;
        for (uintptr_t addr = start_page; addr < end_page; addr += PGSIZE) {
            struct Page *page = pgdir_alloc_page(mm->pgdir, addr, perm);
            if (page == NULL) {
                ret = -E_NO_MEM;
                goto destroy_pgdir;
            }
            char *data = page2kva(page);
            // 整页清零覆盖 BSS 和段边缘，再复制本页的文件数据。
            memset(data, 0, PGSIZE);
            uintptr_t lo = addr < ph.p_va ? ph.p_va : addr;
            uintptr_t hi = addr + PGSIZE < file_end ? addr + PGSIZE : file_end;
            if (lo < hi && !exec_read(data + (lo - addr),
                                     binary + ph.p_offset + (lo - ph.p_va), hi - lo)) {
                ret = -E_INVAL;
                goto destroy_pgdir;
            }
        }
    }

    if (!entry_valid || (elf.e_entry & 1)) {
        ret = -E_INVAL_ELF;
        goto destroy_pgdir;
    }
    ret = mm_map(mm, stack_bottom, USTACKSIZE, VM_READ | VM_WRITE | VM_STACK, NULL);
    if (ret != 0)
        goto destroy_pgdir;
    // 本实验未提供按需分配，预映射可用栈页并留出底部保护页。
    for (uintptr_t addr = stack_bottom + PGSIZE; addr < USTACKTOP; addr += PGSIZE) {
        struct Page *page = pgdir_alloc_page(mm->pgdir, addr, PTE_U | PTE_R | PTE_W);
        if (page == NULL) {
            ret = -E_NO_MEM;
            goto destroy_pgdir;
        }
        memset(page2kva(page), 0, PGSIZE);
    }

    // 只在完整加载后切换地址空间，再释放旧页表。
    bool intr_flag;
    local_intr_save(intr_flag);
    struct mm_struct *old_mm = current->mm;
    mm_count_inc(mm);
    current->mm = mm;
    current->pgdir = PADDR(mm->pgdir);
    asm volatile("fence.i" ::: "memory");
    write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                    ((current->pgdir >> RISCV_PGSHIFT) & SATP64_PPN));
    flush_tlb();
    struct trapframe *tf = current->tf;
    uintptr_t status = tf->status;
    memset(tf, 0, sizeof(*tf));
    tf->gpr.sp = USTACKTOP;
    tf->epc = elf.e_entry;
    tf->status = (status & ~(SSTATUS_SPP | SSTATUS_SIE)) | SSTATUS_SPIE;
    if (old_mm != NULL && mm_count_dec(old_mm) == 0) {
        exit_mmap(old_mm);
        put_pgdir(old_mm);
        mm_destroy(old_mm);
    }
    local_intr_restore(intr_flag);
    return 0;

destroy_pgdir:
    exit_mmap(mm);
    put_pgdir(mm);
destroy_mm:
    mm_destroy(mm);
    return ret;
}

int
do_execve(const char *name, size_t len, unsigned char *binary, size_t size)
{
    char buffer[PROC_NAME_LEN + 1] = {0};
    if (len > PROC_NAME_LEN)
        len = PROC_NAME_LEN;
    if (name == NULL || binary == NULL || size == 0 ||
        !user_mem_check(current->mm, (uintptr_t)binary, size, 0) ||
        !exec_read(buffer, name, len))
        return -E_INVAL;

    int ret = load_icode(binary, size);
    if (ret == 0)
        set_proc_name(current, buffer);
    return ret;
}

int
do_wait(int pid, int *code_store)
{
    if (pid < 0)
        return -E_BAD_PROC;
    if (code_store != NULL &&
        !user_mem_check(current->mm, (uintptr_t)code_store, sizeof(*code_store), 1))
        return -E_INVAL;

    bool intr_flag;
    local_intr_save(intr_flag);
    for (;;) {
        if (current->flags & PF_EXITING)
            do_exit(-E_KILLED);

        bool has_child = 0;
        struct proc_struct *child = pid == 0 ? current->cptr : find_proc(pid);
        for (; child != NULL; child = pid == 0 ? child->optr : NULL) {
            if (child->parent != current)
                break;
            has_child = 1;
            if (child->state != PROC_ZOMBIE)
                continue;

            // 写回失败时保留僵尸进程，允许再次等待。
            if (code_store != NULL &&
                !copy_to_user(current->mm, code_store, &child->exit_code, sizeof(*code_store))) {
                local_intr_restore(intr_flag);
                return -E_INVAL;
            }
            unhash_proc(child);
            remove_links(child);
            local_intr_restore(intr_flag);
            put_kstack(child);
            kfree(child);
            return 0;
        }
        if (!has_child) {
            local_intr_restore(intr_flag);
            return -E_BAD_PROC;
        }

        // 关中断完成检查和休眠登记，避免丢失子进程退出通知。
        current->state = PROC_SLEEPING;
        current->wait_state = WT_CHILD;
        schedule();
    }
}

static int
user_main(void *arg)
{
    (void)arg;
#if defined(TEST)
    return KERNEL_EXECVE2(TEST, TESTSTART, TESTSIZE);
#else
    return KERNEL_EXECVE(exit);
#endif
}


static int
init_main(void *arg)
{
    (void)arg;
    // 在创建用户进程前记录基线，回收所有后代后核对。
    size_t free_pages_before = nr_free_pages();
    size_t allocated_before = kallocated();
    int pid = kernel_thread(user_main, NULL, 0);
    if (pid < 0)
        panic("cannot create user launcher: %e", pid);
    while (do_wait(0, NULL) == 0)
        schedule();

    assert(initproc->cptr == NULL && nr_process == 2);
    cprintf("all user-mode processes have quit.\n");
    assert(nr_free_pages() == free_pages_before);
    assert(kallocated() == allocated_before);
    cprintf("init check memory pass.\n");
    kmonitor(NULL);
    for (;;)
        schedule();
}

//lab4 2412266: 迁移已完成的 idle/init 创建和用户启动路径。
void
proc_init(void)
{
    size_t i;

    list_init(&proc_list);
    for (i = 0; i < HASH_LIST_SIZE; i++)
    {
        list_init(&hash_list[i]);
    }
    nr_process = 0;
    idleproc = initproc = current = NULL;

    idleproc = alloc_proc();
    if (idleproc == NULL)
    {
        panic("cannot allocate idle process");
    }
    idleproc->pid = 0;
    idleproc->state = PROC_RUNNABLE;
    idleproc->kstack = (uintptr_t)bootstack;
    idleproc->need_resched = 1;
    set_proc_name(idleproc, "idle");
    list_add(&proc_list, &idleproc->list_link);
    nr_process++;
    current = idleproc;

    int pid = kernel_thread(init_main, (void *)"Hello world!!", 0);
    if (pid < 0 || (initproc = find_proc(pid)) == NULL)
    {
        panic("cannot create init process");
    }
    set_proc_name(initproc, "init");
    assert(initproc->pid == 1 && initproc->parent == idleproc);
}

// For lab6, set the process's priority (bigger value will get more CPU time)
void lab6_set_priority(uint32_t priority)
{
    cprintf("set priority to %d\n", priority);
    if (priority == 0)
        current->lab6_priority = 1;
    else
        current->lab6_priority = priority;
}
