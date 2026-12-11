#include <unistd.h>
#include <proc.h>
#include <syscall.h>
#include <trap.h>
#include <stdio.h>
#include <pmm.h>
#include <assert.h>
#include <error.h>
#include <vmm.h>
#include <clock.h>
#include <compete_probe.h>

//lab5 function1 2412266: 此层仅解析参数；用户指针检查和具体操作语义由 do_* 函数负责。
//系统调用模块中的入口
static int sys_exit(uint64_t arg[]) { return do_exit((int)arg[0]); }//取出参数，再交给具体实现
//取出用户传来的退出码，把它交给 do_exit()，由 do_exit() 执行真正的退出操作
//这里的 arg[0]，就是分发器从保存的 a1 中取出的第一个参数

static int sys_fork(uint64_t arg[]) {
    return do_fork(0, current->tf->gpr.sp, current->tf);
}
static int sys_wait(uint64_t arg[]) {
    return do_wait((int)arg[0], (int *)(uintptr_t)arg[1]);
}
static int sys_exec(uint64_t arg[]) {
    return do_execve((const char *)(uintptr_t)arg[0], (size_t)arg[1],
                     (unsigned char *)(uintptr_t)arg[2], (size_t)arg[3]);
}
static int sys_yield(uint64_t arg[]) { return do_yield(); }//把请求交给具体实现
static int sys_kill(uint64_t arg[]) { return do_kill((int)arg[0]); }
static int sys_getpid(uint64_t arg[]) { return current->pid; }//获取当前进程的编号PID，然后返回
static int sys_putc(uint64_t arg[]) { cputchar((int)arg[0]); return 0; }
static int sys_pgdir(uint64_t arg[]) { print_pgdir(); return 0; }





static int sys_gettime(uint64_t arg[]){
    return (int)ticks*10;
}
static int sys_lab6_set_priority(uint64_t arg[]){
    uint64_t priority = (uint64_t)arg[0];
    lab6_set_priority(priority);
#ifdef LAB6_COMPETE
    return compete_ready();
#else
    return 0;
#endif
}
static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit]              sys_exit,
    [SYS_fork]              sys_fork,
    [SYS_wait]              sys_wait,
    [SYS_exec]              sys_exec,
    [SYS_yield]             sys_yield,
    [SYS_kill]              sys_kill,
    [SYS_getpid]            sys_getpid,
    [SYS_putc]              sys_putc,
    [SYS_pgdir]             sys_pgdir,
    [SYS_gettime]           sys_gettime,
    [SYS_lab6_set_priority]  sys_lab6_set_priority,
};

#define NUM_SYSCALLS        ((sizeof(syscalls)) / (sizeof(syscalls[0])))




//lab5 function1 2412266
//通用分发器：判断用户请求哪项服务，调用相应处理函数
void syscall(void)
{
    //找到当前进程保存的现场
    assert(current != NULL && current->tf != NULL);//current → 当前进程的 PCB；current->tf → 当前进程本次进入内核时保存的现场
    struct trapframe *tf = current->tf;


    //取出调用号和参数
    uint64_t num = tf->gpr.a0; //num = 用户想调用哪项服务
    uint64_t args[5] = {tf->gpr.a1, tf->gpr.a2, tf->gpr.a3,
                        tf->gpr.a4, tf->gpr.a5};


    //检查编号是否合法，再执行。
    int ret = -E_INVAL;

    if (num < NUM_SYSCALLS && syscalls[num] != NULL)
        ret = syscalls[num](args);//找到编号 num 对应的函数→ 把 args 传给它→ 执行这个函数→ 将返回值保存到 ret

    //把处理结果放回现场
    tf->gpr.a0 = (intptr_t)ret;

    //进入内核时：a0 保存调用号
    //离开内核时：a0 保存返回值
}
