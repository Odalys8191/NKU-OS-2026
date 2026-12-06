# Lab 5 用户程序实验提示词汇总

## 1. 用户态系统调用功能

```text
[PROMPT]
完成 Lab5 用户态系统调用模块，修改 trap.c、kern/syscall/syscall.c，
并检查 user/libs/syscall.c 的 RV64 参数传递和返回值。
保留 lab5 注释，成员 A 的实现标记使用 2412266。

[RELY]
current->tf 保存本次异常现场；a0 为调用号和返回值，a1-a5 为参数。
系统调用号以 libs/unistd.h 为准，do_* 的声明以 proc.h 为准。
已有 SAVE_ALL、RESTORE_ALL、trap、调度器及用户地址检查接口。

[GUARANTEE]
实现 exception_handler、syscall 和 exit/fork/wait/exec/yield/kill/
getpid/putc/pgdir 的全部 sys_* 封装，使请求和返回贯通用户态与内核态。

[SPECIFICATION]
前置条件：trap 已保存现场，current 和 current->tf 有效。
用户 ECALL：epc 加 4 后分发；结果符号扩展并写回现场 a0。
非法调用号：越界、负编号和空表项返回 -E_INVAL。
fork：使用当前用户栈指针和 trapframe。
wait/exec：按真实签名转交参数，在具体服务中验证用户地址。
用户封装：使用固定五参数和显式寄存器，不读取缺省变参。
异常返回：恢复用户 sp 和内核栈入口；COW 写缺页成功后重试原指令。
```

## 2. 创建、加载第一个用户进程及 COW 测试与 Dirty COW


```text
[PROMPT]

**任务**：修改 `/root/projects/NKU-OS-2026` 项目 `lab5` 分支中的 `code/kern/process/proc.c` 及必要的相关文件，完成 Lab5 Member B 的用户进程创建与加载、COW 测试、Dirty COW 教学模拟及修复代码。

**操作要求**：

1. 直接修改项目实际源码，保留前置实验及其他成员已有实现。
2. 仅修改 B 负责的函数及必要辅助代码，不改变公共接口和结构体布局。
3. 保留课程 `lab5` 标记，将本人负责位置的 `YOUR CODE` 替换为学号 `2412103`。
4. 在关键代码处添加简洁中文注释。
5. 不接管 A 的 COW 核心实现和 C 的普通 fork 实现。
6. 不修改官方测试及评分逻辑，不创建报告、文档或其他无关文件，不提交或推送 Git。

**输出要求**：依据以下 [RELY]、[GUARANTEE] 和 [SPECIFICATION]，直接完成代码实现，以本地实际源码为准。仅进行必要的编译检查和代码修复。

---

[RELY]

**相关宏定义**：

PROC_UNINIT
PROC_SLEEPING
PROC_RUNNABLE
PROC_ZOMBIE
PF_EXITING
WT_CHILD
WT_INTERRUPTED
CLONE_VM
PGSIZE
USTACKTOP
USTACKSIZE
ELF_MAGIC
ELF_PT_LOAD
ELF_PF_R
ELF_PF_W
ELF_PF_X
VM_READ
VM_WRITE
VM_EXEC
VM_STACK
SYS_exec

**相关数据结构**：

struct proc_struct;
struct context;
struct trapframe;
struct mm_struct;
struct vma_struct;
struct Page;
struct elfhdr;
struct proghdr;

**已有接口**：

do_fork()
do_exit()
find_proc()
set_proc_name()
wakeup_proc()
schedule()
put_kstack()
unhash_proc()
remove_links()

mm_create()
mm_destroy()
mm_map()
setup_pgdir()
put_pgdir()
exit_mmap()
mm_count_inc()
mm_count_dec()
pgdir_alloc_page()
user_mem_check()
copy_from_user()
copy_to_user()

KERNEL_EXECVE
KERNEL_EXECVE2
kernel_thread_entry()
forkret()
forkrets()

相关宏、结构体、全局变量、函数签名、RISC-V 寄存器定义及 COW 接口均从本地源码读取，不自行假设或重复定义。

---

[GUARANTEE]

必须实现或更新以下函数：

static struct proc_struct *alloc_proc(void);

int kernel_thread(int (*fn)(void *), void *arg,
                  uint32_t clone_flags);

static int init_main(void *arg);

static int user_main(void *arg);

static int kernel_execve(const char *name,
                         unsigned char *binary,
                         size_t size);

static int load_icode(unsigned char *binary,
                      size_t size);

int do_execve(const char *name, size_t len,
              unsigned char *binary, size_t size);

int do_wait(int pid, int *code_store);

函数签名以本地实际源码为准。

此外完成 COW 专项测试代码、Dirty COW 独立教学错误模型及对应修复代码。

允许添加必要的 static 辅助函数。

---

[SPECIFICATION]

## 1. alloc_proc()

保留 Lab4 的 PCB 初始化逻辑，补全 Lab5 新增的退出码、等待状态、子进程及兄弟进程关系字段。分配失败时返回 NULL。

## 2. kernel_thread()

正确构造内核线程初始执行现场，使新线程能够执行指定入口函数及参数，符合 RISC-V 特权级和寄存器恢复约定，与现有 do_fork() 保持兼容。

## 3. init_main()

创建负责启动用户程序的内核线程，正确等待并回收子进程，满足实验框架对 init 进程的要求。

## 4. user_main()

通过已有 KERNEL_EXECVE 相关宏选择并启动用户程序，兼容 Makefile 中的用户程序配置。

## 5. kernel_execve()

按照实际系统调用 ABI 传递程序名称、名称长度、ELF 映像地址和大小，正确发起 exec 系统调用并处理返回值。

## 6. load_icode()

完成以下功能：

- 检查并解析 ELF 文件头及可加载程序段。
- 建立用户地址空间、页表及 VMA。
- 根据 ELF 段属性分配页面并设置访问权限。
- 加载程序段数据，正确处理跨页数据及 BSS 清零。
- 建立用户栈。
- 设置用户程序入口、栈指针及 Trapframe，使进程能够正确进入用户态。
- 维护地址空间引用计数及 TLB 一致性。
- 正确处理非法 ELF、内存不足及映射失败时的资源回收。

## 7. do_execve()

检查程序参数，正确处理旧地址空间及引用计数，调用加载机制建立新程序映像，更新进程名称及执行现场，保留 PID 和父子关系。正确处理加载失败，不产生资源泄漏或无效地址空间引用。

## 8. do_wait()

支持等待指定子进程或任意子进程，正确处理阻塞、唤醒、退出码写回及僵尸进程回收。维护进程链表、哈希表、父子关系和进程数量，与 do_exit() 保持兼容，避免丢失唤醒和重复释放。

## 9. COW Challenge

- 编写必要的 COW 测试代码，覆盖页面共享、父子进程写入隔离、多次 fork、只读页面保护及页面回收。
- 使用独立教学状态模型模拟 COW 状态不一致问题，并实现对应修复，保证权限、页面状态和引用关系一致。
- 错误模型与正常内核隔离，不涉及真实宿主系统漏洞利用。
- 若 A、C 的相关实现尚未完成，先完成 B 可独立实现的代码，保持接口兼容。

直接完成以上代码任务，不撰写实验报告，不进行额外理论分析，不生成冗余测试、日志或说明文件。完成后简要汇报修改内容即可。
```

## 3. 复制用户进程：页范围复制


```text
[PROMPT]
在 lab5/code/kern/mm/pmm.c 的 lab5 function3 标记处实现普通用户页范围复制，交付可被 VMA 层调用的接口，并验证内容、权限和资源所有权。

[RELY]
pmm.h 的 copy_range 声明；get_pte、page_insert、page_remove、unmap_range、exit_range；用户地址范围、PGSIZE、PTE 标志；Page 引用计数、alloc_page/free_page、page2kva/pte2page。核对现有 page_insert 对失败、引用和 A/D 位的处理。

[GUARANTEE]
实现 int copy_range(pde_t *to, pde_t *from, uintptr_t start, uintptr_t end, bool share)。成功返回 0，资源不足返回负错误码。交付页级验证和部分失败的清理责任说明。

[SPECIFICATION]
调用方提供不同的有效页表根、页对齐的用户区间 [start,end)，目标范围初始无映射。普通 dup_mmap 使用 share=false，CLONE_VM 在 copy_mm 层共享 mm。检查实际调用点并明确 share 参数契约；当前没有调用方需要 share=true 时，可保留为明确未支持的路径并返回现有错误码。实际采用的接口决策记录到 ADR。

对源范围已有有效用户页，在相同 VA 建立独立物理页，整页内容相同，保留用户访问及读/写/执行权限，源映射和内容保持不变。页表缺失或无效叶项形成的空洞继续为空洞，遍历可跨页表边界并正确终止。当前基础路径处理普通用户页；已有 PTE_COW 与 copy_range_cow 的语义单独说明，COW 接入交由 A。

分配或插入失败时，释放本层取得但尚未交付的页；已插入的目标页和中间页表由上层统一回收，保证这些映射可被遍历。page_insert 管理的映射引用只计一次。范围、对齐和调用契约沿用框架断言与错误码风格。

执行 make obj/kern/mm/pmm.o。设计真实内核验证：内容相同、物理页不同、双向写隔离、只读权限、空洞、跨页表边界、分配/插入失败。依赖 P2/P3 的运行检查交给 P4，明确当前已取得的证据。
```

## 4. 复制用户进程：VMA 复制


```text
[PROMPT]
在 lab5/code/kern/mm/vmm.c 的 lab5 function3 区域实现 dup_mmap，使新地址空间得到父进程的 VMA 布局和独立页面，与 P1 的失败契约衔接。

[RELY]
mm_struct、vma_struct；mm_create、vma_create、insert_vma_struct、exit_mmap、mm_destroy；P1 copy_range。核对 insert_vma_struct 如何设置 vm_mm、维护顺序和 map_count。阅读 cow.c 了解队友接口；普通复制调用 copy_range(..., false)。

[GUARANTEE]
实现 int dup_mmap(struct mm_struct *to, struct mm_struct *from)。成功返回 0，失败传播负错误码。交付 VMA、映射和页表根的清理责任说明。

[SPECIFICATION]
from 的 VMA 链表有效，调用方持有源 mm 锁。to 是已建立页表根、尚未发布、mm_count 为 0、VMA 链表为空的新 mm，两个 mm 不同。

成功时，目标每个 VMA 的起止地址和 vm_flags 与源相同，链表有序且无重叠；vm_mm 指向目标，map_count 与节点数一致。每个区域通过 P1 复制，源 VMA 与页内容保持不变。空地址空间成功复制为空地址空间。

采用上层统一回收契约：VMA 分配或范围复制失败时返回错误，已创建 VMA 与映射保留在 to 内，由 copy_mm 通过 exit_mmap、put_pgdir、mm_destroy 清理；本层处理尚未入链的临时对象。源 mm 锁归 copy_mm 管理。指出普通 dup_mmap 与队友 dup_mmap_cow 当前失败清理约定的差别，供后续接入使用。

执行 make obj/kern/mm/vmm.o。验证空 VMA、多 VMA、空洞和权限、不同 VMA 共用页表页、中途分配失败及清理后资源恢复。需要完整创建链路的运行检查交给 P4。
```

## 5. 复制用户进程：地址空间与进程创建


```text
[PROMPT]
更新 lab5/code/kern/process/proc.c 的 copy_mm 和 do_fork，完成成员 C 的普通 fork。沿用创建框架，补齐用户 mm 和失败回收，使父子从同一次 fork 分别继续执行。

[RELY]
P1/P2；alloc_proc、setup_kstack/put_kstack、setup_pgdir/put_pgdir、copy_thread、get_pid、hash_proc、set_links、wakeup_proc；mm_count_inc/dec、lock_mm/unlock_mm；sys_fork 传入的 sp/tf、exception_handler 对 epc 的更新；do_exit/do_wait；boot_pgdir_pa、PADDR、proc_run 的 satp 约定。

[GUARANTEE]
完成 static int copy_mm(uint32_t clone_flags, struct proc_struct *proc) 和 int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf)。交付三条 mm 路径表、发布不变量、失败资源表及实测结果。

[SPECIFICATION]
copy_mm 支持：
1. current->mm==NULL：内核线程，proc->mm=NULL，使用 boot_pgdir_pa。
2. 有用户 mm 且含 CLONE_VM：共享同一 mm 和页表根，增加一次 mm 引用；PCB、内核栈、trapframe 独立。
3. 有用户 mm 且不含 CLONE_VM：新建 mm 和页表根，在源 mm 锁保护下通过 dup_mmap 普通深复制。成功时新 mm 引用为 1，proc->pgdir 为新根页的物理地址；保留 setup_pgdir 建立的内核映射。

复制失败时释放新映射、中间页表、根页与 mm 元数据，释放源锁并返回原错误，使 proc 保持可由 do_fork 销毁的状态。共享路径后续失败只撤销本次引用。

do_fork 建立 PCB、独立内核栈和执行现场，设置父子关系。父进程返回孩子 PID；孩子 tf 的 a0 为 0，epc 指向系统调用之后。用户 fork 继承传入的合法用户 sp；内核线程沿用 stack==0 的既有约定。结合 copy_thread 和 sys_fork 核实这些状态。

完成可能失败的准备后，在本地中断保护下取得唯一 PID，加入哈希和进程树，转为可运行。set_links 已增加 nr_process，计数只更新一次。容量限制沿用 MAX_PROCESS 和 -E_NO_FREE_PROC。发布前任何失败都释放 PCB、内核栈和本次 mm 引用；引用归零时释放映射和元数据，尤其补齐第二次容量检查失败后的 mm 回收。

普通路径使用 dup_mmap；在交接中标明 A 后续接入 dup_mmap_cow 的位置与清理契约，保留现有 cow.c 和 B 的检查。

执行 make，使用真实 QEMU 验证内核线程启动和 hello，再运行 forktest，记录两端返回值、用户栈/epc、父子关系与退出回收。完整用例及失败注入由 P4 汇总。
```

## 6. 其余系统调用：退出、让出 CPU 与终止请求


```text
[PROMPT]
完成 proc.c 中 do_exit、do_yield 和 do_kill，衔接现有调度与 do_wait。
成员 A 的 lab5 实现使用学号 2412266 标记。

[RELY]
PCB 包含 state、exit_code、flags、wait_state、parent、cptr、yptr、optr。
使用 PROC_ZOMBIE、PF_EXITING、WT_CHILD、WT_INTERRUPTED 等已有定义。
可调用 mm_count_dec、exit_mmap、put_pgdir、mm_destroy、find_proc、
wakeup_proc 和 schedule；initproc 负责收养孤儿进程。

[GUARANTEE]
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);

[SPECIFICATION]
do_exit：当前进程必须不是 idle/init。先切回内核页表，再减少 mm 引用；
最后一个使用者退出时释放 mm。保存退出码、进入僵尸态，唤醒等待父进程，
将子进程交给 init 并维护双向兄弟链，最后调度离开。
PCB 和当前内核栈由 wait 回收。
do_yield：设置 need_resched，返回 0，由统一用户态返回路径调度。
do_kill：有效目标设置 PF_EXITING；可中断等待者被唤醒。
非法、受保护、已退出或重复请求的目标返回 -E_INVAL。
进程状态及关系更新在单 hart 关中断临界区内完成。
```

## 7. COW 集成与正常功能验证


```text
[PROMPT]
在已有普通 fork 和 COW 接口上完成私有 fork 的 COW 集成及正常功能验证。
[RELY]
PTE_COW=0x100，VMA VM_WRITE 表示逻辑可写；Page.ref 记录页面映射引用。
已有 page_insert、get_pte、exit_mmap、tlb_invalidate 和 mm 管理接口。
[GUARANTEE]
实现 copy_range_cow、dup_mmap_cow、cow_resolve、cow_prepare_write；
copy_mm 默认走 COW，LAB5_EAGER_FORK 保留普通复制对照。
[SPECIFICATION]
fork：共享原物理页，原可写页在父子两侧清 W 并置 COW；真正只读页保持只读。
写入：先检查 VMA 和 PTE；多引用分配副本，单引用恢复权限，成功后重试写指令。
失败：保留原映射，清理未发布的子映射和页表，维护引用计数。
内核写用户空间：通过 copy_to_user 提前解除 COW。
验证：检查共享物理页、引用变化、父子隔离、多次 fork、只读保护和资源回收。
```

## 8. GDB 调试系统调用及返回：初始请求


```text
我需要完成lab5的分支任务：gdb 调试系统调用以及返回，
你需要查看实验指导文档，给我在mac终端下一步步操作的命令行工作流，
并且讲解预期观察结果。
```

## 9. GDB 调试系统调用及返回：同步 COW 后更新工作流

```text
同步这个版本，给出更新后完整的GDB实验工作流，参考目前的一些失败日志。
```
