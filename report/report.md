# OS\-lab6

# **实验基本信息**

|项目|内容|
|---|---|
|**实验名称**|Lab 6: 进程调度|
|**小组成员** |2412266\-杨滢、2412103\-唐健、2412566\-曹子衿|
|**完成日期**|2026\-12\-25|

## **小组分工**

### （1）练习分工

|成员|负责的练习/模块|
|---|---|
|2412266\-杨滢|前序代码迁移；功能模块一：调度器框架准备、代码更新与理解；Challenge 1：FIFO／FCFS 调度算法|
|2412103\-唐健|功能模块二全部：RR 调度算法，Challenge 1：SJF、HRRN 调度算法|
|2412566\-曹子衿|功能模块三 Stride 调度算法、Challenge 1 优先级调度算法及两种算法的测试与定量比较|

### （2）实验报告撰写分工

|成员|负责的练习/模块|
|---|---|
|2412266\-杨滢|第三、六章；4\.1、4\.2、5\.1、5\.2|
|2412103\-唐健|第六章；4\.3；4\.5\.3；4\.5\.4；5\.3；5\.4|
|2412566\-曹子衿|第六章；4\.4、4\.5\.5、4\.5\.6、5\.5|

---

# **一、实验目的**

- 理解操作系统的调度管理机制

- 熟悉 ucore 的系统调度器框架，实现缺省的Round\-Robin 调度算法

- 基于调度器框架实现一个\(Stride Scheduling\)调度算法来替换缺省的调度算法

---

# **二、实验环境**

## 你们使用的 AI 工具

|成员|AI 编程工具|底层模型|备注|
|---|---|---|---|
|2412266\-杨滢|OpenAI Codex|GPT\-6\.1 Astra|无|
|2412103\-唐健|OpenAI Codex|GPT\-6\.2 Astra|无|
|2412566\-曹子衿|OpenAI Codex|GPT\-6\.1 Sol|无|

## 2\.2 实验环境

**2412266\-杨滢**

在 Windows 11 上使用 WSL2 搭建实验环境，Linux 发行版为 Ubuntu 26\.04 LTS，架构为 `x86_64`。本地 GCC 版本为 15\.2\.0，内核及用户程序使用 `riscv64-unknown-elf-gcc` 15\.1\.0 交叉编译为 RISC\-V 64 位程序。运行环境为 QEMU 10\.2\.1 的 `virt` 机型和 OpenSBI v1\.8，单 hart，物理内存为 128 MB，时间片上限为 5 ticks



**2412103\-唐健**

在 Windows 11 上使用 WSL2 搭建实验环境，Linux 发行版为 Ubuntu 26\.04 LTS，架构为 `x86_64`。本地 GCC 版本为 15\.2\.0，内核及用户程序使用 `riscv64-unknown-elf-gcc` 15\.1\.0 交叉编译为 RISC\-V 64 位程序。运行环境为 QEMU 10\.2\.1 的 `virt` 机型和 OpenSBI v1\.8，单 hart，物理内存为 128 MB，时间片上限为 5 ticks



**2412566****\-****曹子衿**

在 Apple Silicon Mac 上使用项目已有的 Docker 镜像，容器为 Ubuntu 22\.04\.5 LTS，架构为 `linux/amd64`。队列测试用容器内的 GCC 编译，内核及用户程序用 SiFive GCC 10\.2\.0 交叉编译为 RISC\-V 64 位程序。运行环境为 QEMU 4\.1\.1 的 `virt` 机型和 OpenSBI v0\.4，单 hart，时间片上限为 5 ticks。

---

# 三、实验整体逻辑分析

**负责人：** 2412266\-杨滢

## 3\.1 本章节的逻辑主线

本章实验围绕操作系统中的**进程调度与 CPU 资源分配**展开。

在 Lab5 中已经实现了一个简单的进程调度机制，通过遍历全局进程链表寻找下一个可运行进程。这种方式能够满足基本的进程调度需求，但是进程选择规则直接包含在调度函数中，当需要改变调度策略时，就需要修改原有的调度逻辑。此外，不同类型的任务对 CPU 资源分配有着不同的需求，例如，交互式任务通常希望得到及时响应，计算密集型任务更加关注执行效率，而具有不同优先级的任务可能需要获得不同比例的 CPU 时间，单一的调度算法难以同时满足这些需求。

因此，本次实验首先对原有的进程调度机制进行改进，将不同调度算法共有的操作抽象出来，建立统一的调度器框架。通过引入调度类和独立的运行队列，将进程的入队、出队、选择以及时间片更新等操作交给具体的调度算法实现，使得操作系统能够在保留原有进程管理和上下文切换机制的基础上，灵活地更换调度策略。

在此基础上，我们首先通过实现 Round Robin 调度算法，解决多个可运行进程如何轮流获得 CPU 使用机会的问题；随后进一步实现 Stride 调度算法，使不同进程能够按照优先级比例获得 CPU 时间；最后扩展实现 FIFO、SJF、HRRN 和优先级调度算法，并通过不同工作负载下的实验结果，分析各种调度策略对进程等待时间、周转时间、响应时间以及 CPU 资源分配的影响。

## 3\.2 功能的逐步实现

1. **首先，补回前序实验代码，为进程调度提供完整的运行基础。**

    进程调度需要建立在进程能够正常创建、执行和切换的基础上。其中，物理内存管理为进程控制块、内核栈和页表提供内存资源，虚拟内存管理为各进程提供相应的地址空间，中断处理机制使操作系统能够在用户程序执行期间重新获得 CPU 的控制权，而进程管理和上下文切换机制则保证不同进程能够正确地暂停和恢复执行。因此，需要首先将 Lab2 至 Lab5 中已经实现的相关功能迁移到本次实验的代码框架中，为后续调度算法的实现和验证提供基础。

2. **接着，更新进程控制块的初始化逻辑，使进程能够参与新的调度过程。**

    随着独立运行队列和多种调度算法的引入，调度器需要知道每个进程属于哪个运行队列、剩余多少时间片，以及进程对应的优先级和 stride 值等信息。因此，需要更新 `alloc_proc()`，在创建进程时完成这些新增字段的初始化。

3. **随后，完善时钟中断处理和通用调度器框架，建立完整的调度流程。**

    在进程具备参与调度所需要的状态信息后，还需要解决何时进行调度以及如何完成调度的问题。为此，我们修改 `interrupt_handler()`，使每次时钟中断都能够通过 `sched_class_proc_tick()` 将时钟节拍传递给当前调度算法，由具体算法决定是否更新时间片以及是否设置 `need_resched` 标志。同时，结合 Lab6 提供的调度类接口，对原有的 `schedule()` 进行适配，使其能够通过统一接口完成进程入队、下一进程选择和进程出队，并在需要时调用 `proc_run()` 完成进程切换。

4. **然后，实现 Round Robin 调度算法，使多个进程能够按照时间片轮流执行。**

    在建立统一的调度框架后，首先实现规则相对简单的 RR 调度算法。RR 使用双向链表维护运行队列，将新进入就绪状态的进程加入队尾，每次选择队首进程执行，并利用时钟中断逐渐消耗当前进程的剩余时间片。当时间片耗尽时，当前进程请求重新调度，如果其仍然具备运行条件，就重新加入队尾等待下一轮执行。通过这一过程，可以将前面实现的运行队列管理、时钟节拍处理和进程切换机制结合起来，同时解决单个进程长时间占用 CPU 的问题。

5. **在 RR 调度的基础上，进一步实现 Stride 调度算法，使 CPU 时间能够按照进程优先级进行分配。**

    当不同进程具有不同优先级时，还需要进一步考虑如何控制各进程获得的 CPU 时间比例。因此，我们引入 Stride 调度算法，为每个进程维护一个累计的 stride 值，并根据优先级确定每次调度后该值的增长幅度。由于每次调度都需要选择 stride 值最小的进程，因此进一步使用斜堆组织运行队列，提高最小值的查找效率，同时处理 stride 持续累加可能产生的整数溢出问题。通过实现 Stride，可以在复用已有调度框架的同时，进一步理解不同的进程选择规则和运行队列组织方式如何影响 CPU 资源的分配。

6. **接下来，扩展实现其他基本调度算法，进一步研究不同调度目标下的进程选择策略。**

    RR 和 Stride 分别考虑了进程之间的轮流执行和按优先级比例分配 CPU 时间，而实际调度过程中还需要考虑任务到达顺序、预计执行时间、已经等待的时间以及任务的重要程度等因素。因此，我们进一步实现 FIFO、SJF、HRRN 和优先级调度算法。其中，FIFO 按照进程进入就绪队列的先后顺序进行调度，SJF 优先选择预计运行时间较短的任务，HRRN 在考虑任务执行时间的同时引入等待时间，优先级调度则根据进程的重要程度确定执行顺序。这些算法均通过已有的调度类接口接入系统，从而可以在相同的进程管理和调度框架下研究不同调度策略的特点。

7. **最后，对各调度算法进行功能验证和定量分析。**

    在各种调度算法实现完成后，需要首先通过实际运行验证进程的入队、出队、选择、阻塞、唤醒及退出等过程是否符合预期。由于不同调度算法即使都能够正确完成同一组任务，其执行顺序和各进程获得 CPU 的时间也可能存在明显差异，因此还需要进一步进行定量比较。我们通过设置等长任务、长短任务混合、不同到达时间以及不同优先级等测试场景，记录进程的等待时间、周转时间、首次响应时间、吞吐量和实际切换次数等指标，并结合各调度算法的实现原理分析产生这些差异的原因，从而明确不同调度算法的优势、局限及适用场景。

---

# 四、实验内容与实现

## 4\.1 前序代码迁移

**负责人：** 2412266\-杨滢

本次实验依赖 Lab2～Lab5 中已经实现的物理内存管理、虚拟内存管理、中断处理和进程管理等功能。因此，我们以 Lab5 的完整代码为基础，对照 Lab6 提供的代码框架，将前序实验中已经实现的功能迁移到相应位置，并结合本次实验新增的调度接口进行适配。

具体迁移内容如下表所示。

在迁移过程中，Lab6 对进程控制块、时钟中断处理和调度器框架进行了较大的调整。其中，`proc_struct` 新增了运行队列、时间片和 Stride 调度相关字段，`sched.c` 引入了统一的调度类接口，时钟中断也需要进一步承担驱动进程调度的功能。

`alloc_proc()`、`interrupt_handler()` 和 `schedule()` 等函数具体实现与分析将在功能模块一中展开。

## 4\.2 功能模块一：调度器框架准备、代码更新与理解

**负责人：**2412266\-杨滢

### 4\.2\.1 任务一：更新进程控制块初始化

#### 4\.2\.1\.1 模块功能描述

Lab6调度器引入了独立的运行队列，需要支持 RR 和 Stride 等不同的调度算法。此时，操作系统需要记录该进程属于哪个运行队列、在运行队列中的位置、剩余的时间片以及参与 Stride 调度所需要的优先级和累计调度值等信息。

因此，Lab6 在 `kern/process/proc.h` 的 `struct proc_struct` 中增加了以下六个字段。

```Plain Text
struct run_queue *rq;
list_entry_t run_link;
int time_slice;

skew_heap_entry_t lab6_run_pool;
uint32_t lab6_stride;
uint32_t lab6_priority;
```

这些字段的具体含义及初始化要求如下。

需要在保留前序实验已有初始化逻辑的基础上，更新 `alloc_proc()` 函数，使每个新创建的进程都具有确定且符合调度框架要求的初始状态，为后续进程入队、出队、时间片维护以及优先级调度提供基础。

#### 4\.2\.1\.2 需要实现／修改的函数

涉及文件：`kern/process/proc.c`

```Plain Text
static struct proc_struct *alloc_proc(void);
```

**功能说明：**

- 通过 `kmalloc()` 为新进程分配进程控制块所需要的内存空间，并在分配失败时返回 `NULL`。

- 保留 Lab4 和 Lab5 中已有的进程控制块初始化逻辑，包括进程状态、进程编号、内核栈、执行上下文、地址空间、父子进程关系以及等待状态等信息。

- 初始化进程所属的运行队列指针 `rq`，使新创建的进程处于尚未加入任何运行队列的状态。

- 初始化链表节点 `run_link` 和斜堆节点 `lab6_run_pool`，为不同调度算法组织运行队列提供基础。

- 初始化进程的剩余时间片 `time_slice`、累计调度值 `lab6_stride` 和优先级 `lab6_priority`。

- 将进程控制块的初始化与进程入队操作分开，在后续进程创建工作完成后，由 `wakeup_proc()` 负责将进程加入运行队列。

#### 4\.2\.1\.3 最终提示词

最终提示词整理如下：

```Plain Text
[PROMPT]

你正在完成基于 RISC-V 64 位架构的 ucore 操作系统实验 Lab6：进程调度。

当前已经完成 Lab2～Lab5 的前序代码迁移，需要完成功能模块一的任务一：
更新进程控制块初始化函数 alloc_proc()，使其能够支持 Lab6 新增的
运行队列管理、Round Robin 调度和 Stride Scheduling 调度。

请先阅读以下文件，理解进程控制块的定义、运行队列结构以及进程创建流程：

1. kern/process/proc.c
2. kern/process/proc.h
3. kern/schedule/sched.c
4. kern/schedule/sched.h
5. libs/list.h
6. libs/skew_heap.h

在 kern/process/proc.c 中标有以下注释的位置完成更新：

//lab6 function1-1 YOUR CODE update alloc_proc

保留该注释，并将 YOUR CODE 替换为学号 2412266。

需要实现的函数为：

static struct proc_struct *alloc_proc(void);

[RELY]

可以依赖当前项目中已经提供的数据结构和接口：

1. struct proc_struct

   前序实验已经定义了进程状态、进程编号、内核栈、地址空间、
   执行上下文、父子进程关系等字段。

   Lab6 新增以下六个调度相关字段：

   struct run_queue *rq;
   list_entry_t run_link;
   int time_slice;
   skew_heap_entry_t lab6_run_pool;
   uint32_t lab6_stride;
   uint32_t lab6_priority;

2. kmalloc(size_t size)

   用于分配进程控制块所需要的内核内存空间。

3. memset(void *s, char c, size_t n)

   用于初始化进程控制块的内存区域。

4. list_init(list_entry_t *elm)

   用于初始化双向循环链表节点，使节点的前驱和后继指针指向自身。

5. skew_heap_init(skew_heap_entry_t *a)

   用于初始化斜堆节点，使其 parent、left 和 right 指针均为 NULL。

6. boot_pgdir_pa

   用于初始化新进程默认使用的页表物理地址。

7. do_fork() 和 wakeup_proc()

   do_fork() 负责完成进程创建过程，wakeup_proc() 负责将完成创建的
   进程转换为可运行状态并加入运行队列。

[GUARANTEE]

生成的代码需要满足以下约束：

1. 保持 alloc_proc() 原有函数签名不变。

2. 保留 Lab4 和 Lab5 中已有的全部 PCB 初始化逻辑，
   不能删除或改变原有字段的初始化语义。

3. 使用当前项目中实际定义的 struct proc_struct，
   不自行修改结构体定义或引入额外的调度字段。

4. 使用项目已有的链表和斜堆初始化接口，
   不直接手动构造链表和斜堆的内部指针关系。

5. alloc_proc() 只负责分配和初始化 PCB，
   不能在此函数中调用 wakeup_proc() 或调度类的 enqueue()，
   不能提前将进程加入运行队列。

6. 保持与 RR、Stride 和其他扩展调度算法的兼容性，
   不在此函数中实现具体调度算法的选择逻辑。

7. 保留原有 lab6 注释，并使用学号 2412266 标记本任务的修改。

[SPECIFICATION]

1. 使用 kmalloc(sizeof(struct proc_struct)) 分配 PCB。
   如果分配失败，立即返回 NULL。

2. 保留原有 PCB 字段的初始化，包括：

   state = PROC_UNINIT；
   pid = -1；
   runs = 0；
   need_resched = 0；
   pgdir = boot_pgdir_pa；
   初始化执行上下文、进程链表节点和哈希链表节点；
   初始化父子进程关系及等待状态。

3. 在原有初始化逻辑之后增加以下调度字段的初始化：

   （1）将 proc->rq 设置为 NULL，
        表示进程尚未加入运行队列。

   （2）调用 list_init(&proc->run_link)，
        将运行队列链表节点初始化为独立的空节点。

   （3）将 proc->time_slice 设置为 0，
        后续由具体调度算法在进程入队时分配有效时间片。

   （4）调用 skew_heap_init(&proc->lab6_run_pool)，
        初始化进程对应的斜堆节点。

   （5）将 proc->lab6_stride 设置为 0，
        作为进程参与 Stride 调度时的初始累计值。

   （6）将 proc->lab6_priority 设置为 1，
        保证未主动设置优先级的进程具有有效的默认优先级，
        避免计算步长时出现除零问题。

4. 初始化完成后返回进程控制块指针。

5. 完成代码后进行编译和运行验证，重点检查：

   - 新进程是否处于 PROC_UNINIT 状态；
   - rq 是否为 NULL；
   - run_link 是否为空链表节点；
   - 斜堆节点的三个指针是否均为 NULL；
   - 时间片、stride 和优先级是否符合预期；
   - 原有地址空间和进程关系字段是否正确初始化；
   - 释放测试 PCB 后空闲物理页数量是否恢复。

请给出完整的 alloc_proc() 实现，并解释各个新增字段采用上述初始值的原因，
以及这些字段在后续进程调度过程中的作用。
```

#### 4\.2\.1\.4 核心代码实现与分析

在 `kern/process/proc.c` 中，更新后的 `alloc_proc()` 函数实现如下。

```Plain Text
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
```

本次修改主要集中在函数末尾新增的六个调度相关字段。下面分别分析其初始化方式以及设计原因。

**（1）初始化运行队列指针 ****`rq`**

```Plain Text
proc->rq = NULL;
```

`rq` 用于记录当前进程所属的运行队列。

当 `alloc_proc()` 刚刚完成 PCB 的分配时，进程的内核栈、地址空间、执行上下文以及进程之间的关系还没有全部建立完成，此时进程仍然处于 `PROC_UNINIT` 状态，尚不具备参与调度的条件。因此将 `rq` 初始化为 `NULL`，表示该进程当前不属于任何运行队列。

在后续进程创建完成后，`do_fork()` 会调用 `wakeup_proc()`，将进程状态修改为 `PROC_RUNNABLE`，并通过具体调度类的 `enqueue()` 接口将进程加入运行队列。此时，调度算法再将 `proc->rq` 设置为对应的运行队列地址。

**2）初始化运行队列链表节点 ****`run_link`**

```Plain Text
list_init(&proc->run_link);
```

`run_link` 用于将进程连接到调度器的运行队列中。虽然前面已经通过 `memset()` 将整个 PCB 清零，但空双向循环链表要求节点的前驱和后继指针均指向自身，因此仍需调用 `list_init()` 进行初始化，保证后续入队、出队及空链表判断能够正确执行。

**（3）初始化剩余时间片 ****`time_slice`**

```Plain Text
proc->time_slice = 0;
```

新创建的进程尚未获得 CPU，因此将剩余时间片初始化为 0。待进程首次进入运行队列时，再由具体调度算法根据运行队列的最大时间片进行分配，使时间片的管理由调度策略统一负责。

**（4）初始化斜堆节点 ****`lab6_run_pool`**

```Plain Text
skew_heap_init(&proc->lab6_run_pool);
```

Stride 调度算法使用斜堆组织可运行进程。调用 `skew_heap_init()` 将节点的父指针、左子节点指针和右子节点指针均设置为 `NULL`，使其处于尚未加入斜堆的独立状态。

**（5）初始化 Stride 调度参数**

```Plain Text
proc->lab6_stride = 0;
proc->lab6_priority = 1;
```

将 `lab6_stride` 初始化为 0，表示新进程尚未获得调度机会。将默认优先级设置为 1，是因为 Stride 算法需要通过 `BIG_STRIDE / priority` 计算步长，若初始优先级为 0，就可能产生除零错误。后续用户进程可以通过系统调用修改自身的优先级。

#### 4\.2\.1\.5 实现迭代过程

本任务实际经历了 **1 次实现迭代**。

###### （1）第一次迭代

**遇到的问题：**

分析 Lab5 中原有的 `alloc_proc()` 时发现，虽然已经通过 `memset()` 对整个 PCB 进行了清零，但该操作无法满足新增调度字段的全部初始化要求。例如，链表节点需要建立自环，进程优先级也需要设置为非零值。

**问题解决策略：**

在提示词的 `[SPECIFICATION]` 中明确各调度字段的初始值，并在 `[RELY]` 中补充 `list_init()` 和 `skew_heap_init()` 接口。同时要求保留前序实验的初始化逻辑，将进程入队操作留给后续的 `wakeup_proc()` 完成。

**验证结果：**

通过调用实际的 `alloc_proc()` 创建进程控制块，并使用断言检查各字段的初始状态，得到以下测试结果。

```Plain Text
[A] PCB initialization PASS
```

新增调度字段及原有 PCB 字段均符合初始化要求，释放进程控制块后空闲物理页数量恢复至分配前的水平。

**关键改进点总结：**

1. 明确区分内存清零与数据结构初始化。

2. 为 Stride 调度设置有效的默认优先级。

3. 将进程控制块初始化与进程入队操作分离，避免尚未完成创建的进程参与调度。

### 4\.2\.2 任务二：更新时钟中断处理

RR 和 Stride 调度算法都需要利用周期性的时钟中断维护进程的剩余时间片。

在前面的实验中，时钟中断主要负责设置下一次时钟事件、维护系统时钟计数以及定期触发调度。Lab6 引入统一调度框架后，不同调度算法对时钟节拍的处理方式存在差异，因此需要将时间片的管理交给具体调度算法。

这里通过更新 `interrupt_handler()`，将每次时钟中断产生的节拍传递给当前调度类，使调度算法能够根据自身规则决定是否触发重新调度。

#### 4\.2\.2\.2 需要实现／修改的函数

```Plain Text
void interrupt_handler(struct trapframe *tf);
```

**功能说明：**

- 根据 `tf->cause` 判断中断类型。

- 在时钟中断发生时重新设置下一次时钟事件。

- 更新系统时钟计数 `ticks`。

- 通过 `sched_class_proc_tick(current)` 将时钟节拍传递给当前调度类。

- 保留其他中断类型的处理逻辑。

#### 4\.2\.2\.3 最终提示词

最终提示词整理如下：

```Plain Text
[PROMPT]
请在前序实验中断处理代码的基础上，完成 Lab6 中
kern/trap/trap.c 的 interrupt_handler() 更新，
使时钟中断能够驱动统一调度框架。

[RELY]
1. struct trapframe 中的 cause 字段用于识别中断原因。
2. IRQ_S_TIMER 表示监管者模式时钟中断。
3. clock_set_next_event() 用于设置下一次时钟事件。
4. ticks 用于记录系统时钟节拍数。
5. current 指向当前正在运行的进程。
6. sched_class_proc_tick() 用于调用当前调度类的时钟处理接口。
7. trap() 已经实现返回用户态之前对 need_resched 的检查。

[GUARANTEE]
1. 保留前序实验中其他中断类型的处理逻辑。
2. 保留 lab6 function1-2 注释，将 YOUR CODE 替换为 2412266。
3. 不在中断处理函数中直接实现具体调度算法。
4. 不在 interrupt_handler() 中直接调用 schedule()。
5. 保证时钟中断能够持续产生。

[SPECIFICATION]
1. 提取中断原因，判断是否为 IRQ_S_TIMER。
2. 调用 clock_set_next_event() 设置下一次时钟事件。
3. 执行 ticks++，更新系统时钟计数。
4. 当 current != NULL 时，每个时钟节拍均调用
   sched_class_proc_tick(current)。
5. 当 current == NULL 时，正常更新系统时间，
   避免访问无效的进程控制块。
6. 验证普通进程、空闲进程及 current 为空时的处理结果，
   检查时钟节拍能否正确传递给调度类。
```

#### 4\.2\.2\.4 核心代码实现与分析

在 `kern/trap/trap.c` 中，更新后的 `interrupt_handler()` 函数实现如下。

```Plain Text
//lab6 function1-2 2412266 update interrupt_handler
void interrupt_handler(struct trapframe *tf)
{
    uintptr_t cause = tf->cause &
                      ~((uintptr_t)1 << (__riscv_xlen - 1));

    if (cause == IRQ_S_TIMER) {
        clock_set_next_event();
        ticks++;

        if (current != NULL)
            sched_class_proc_tick(current);

        return;
    }

    print_trapframe(tf);
    panic("unexpected interrupt");
}
```

**（1）识别时钟中断**

```Plain Text
uintptr_t cause = tf->cause &
                  ~((uintptr_t)1 << (__riscv_xlen - 1));
```

在 RISC\-V 架构中，`scause` 寄存器的最高位用于区分中断和异常，其余位表示具体原因。因此，通过位运算清除最高位，提取中断编号，再与 `IRQ_S_TIMER` 进行比较。

**（2）设置下一次时钟事件并更新系统时间**

```Plain Text
clock_set_next_event();
ticks++;
```

每次时钟中断发生后，都需要重新设置下一次时钟事件，从而保证时钟中断能够周期性产生。同时递增 `ticks`，为系统计时、进程运行时间统计以及后续调度算法的性能分析提供依据。

**（3）将时钟节拍传递给调度框架**

```Plain Text
if (current != NULL)
    sched_class_proc_tick(current);
```

`current` 为空时，系统尚不存在可以处理时间片的当前进程，因此只需要维护系统时间。

当 `current` 有效时，通过 `sched_class_proc_tick()` 将时钟节拍交给调度框架。对于普通进程，框架调用当前调度类的 `proc_tick()`；对于空闲进程，则直接设置 `need_resched` 标志。

这样，RR 和 Stride 可以利用时钟节拍消耗时间片，而非抢占式 FIFO 可以保持当前进程继续执行，各调度算法均可复用相同的时钟中断处理逻辑。

**（4）通过 ****`need_resched`**** 触发重新调度**

在 `trap()` 返回用户态之前，已有如下判断。

```Plain Text
if (current->need_resched)
{
    schedule();
}
```

当具体调度算法判断时间片耗尽时，将 `need_resched` 设置为 1。随后，内核在完成中断处理、准备返回用户态时检查该标志并执行调度，从而将时间片更新与实际进程切换分开。

#### 4\.2\.2\.5 实现迭代过程

本任务经历了 **1 次代码实现迭代和 1 次测试完善**。

###### （1）第一次迭代

**遇到的问题：**

Lab5 中原有的时钟中断处理逻辑如下。

```Plain Text
if (ticks % TICK_NUM == 0) {
    print_ticks();
    if (current != NULL)
        current->need_resched = 1;
}
```

原有实现每经过固定数量的时钟节拍便直接设置重新调度标志。如果继续采用这一方式，具体调度算法就无法在每个时钟节拍更新剩余时间片，同时还会使非抢占式调度算法受到固定调度周期的影响。

**问题解决策略：**

在提示词中明确要求每次时钟中断均调用 `sched_class_proc_tick(current)`，由具体调度类决定如何处理时间片及重新调度请求。

**验证结果：**

修改后系统能够持续产生时钟中断，`ticks` 正常增长，FIFO 调度下的进程也能够连续运行多个时钟周期。

###### （2）第二次迭代：完善测试方法

**遇到的问题：**

由于 FIFO 的 `proc_tick()` 为空操作，仅观察系统时间增长和进程持续运行，无法判断时钟中断是否真正调用了调度类接口。

**问题解决策略：**

在专项测试中临时将 FIFO 的 `proc_tick()` 替换为测试回调函数，通过记录调用次数、减少剩余时间片以及设置重新调度标志，验证时钟节拍的传递过程。

```Plain Text
static void a_tick_probe(struct run_queue *rq,
                         struct proc_struct *proc)
{
    a_tick_calls++;
    assert(rq != NULL && proc == current);

    proc->time_slice--;

    if (proc->time_slice == 0)
        proc->need_resched = 1;
}
```

**验证结果：**

QEMU 输出如下。

```Plain Text
[A] timer null current policy dispatch and idle reschedule PASS
```

**关键改进点总结：**

1. 将固定周期触发调度改为每个时钟节拍调用统一调度接口。

2. 增加对 `current` 有效性的判断。

3. 通过测试回调验证时钟中断与调度类之间的实际调用关系。

### 4\.2\.3 任务三：理解调度器框架的实现与适配

#### 4\.2\.3\.1 调度类结构体分析

在 `kern/schedule/sched.h` 中，ucore 通过 `struct sched_class` 定义了统一的调度接口。

```Plain Text
struct sched_class
{
    const char *name;

    void (*init)(struct run_queue *rq);

    void (*enqueue)(struct run_queue *rq,
                    struct proc_struct *proc);

    void (*dequeue)(struct run_queue *rq,
                    struct proc_struct *proc);

    struct proc_struct *(*pick_next)(struct run_queue *rq);

    void (*proc_tick)(struct run_queue *rq,
                      struct proc_struct *proc);
};
```

各成员的作用及调用时机如下表所示。

之所以使用函数指针组织调度接口，是因为不同调度算法具有相同的操作需求，但是具体实现方式存在差异。

例如，RR 的 `pick_next()` 需要选择链表中的队首进程，而 Stride 的 `pick_next()` 需要选择斜堆中 stride 值最小的进程。如果直接在 `schedule()` 中实现这些选择规则，每增加一种调度算法，都需要修改原有调度函数。

使用函数指针后，调度框架只需要统一调用：

```Plain Text
sched_class->pick_next(rq);
```

具体执行哪个函数由 `sched_class` 当前指向的调度类决定。这相当于在 C 语言中实现了类似面向对象编程中多态的机制，使调度框架与具体调度算法相互解耦。

#### 4\.2\.3\.2 运行队列结构体分析

在 Lab5 的实际代码中，并没有单独定义 `struct run_queue`，调度器通过遍历全局进程链表 `proc_list`，寻找状态为 `PROC_RUNNABLE` 的进程。

Lab6 则引入了独立的运行队列结构体。

```Plain Text
struct run_queue
{
    list_entry_t run_list;
    unsigned int proc_num;
    int max_time_slice;

    skew_heap_entry_t *lab6_run_pool;
};
```

两个实验中进程组织方式的区别如下。

Lab6 同时支持链表和斜堆，主要是为了满足不同调度算法对运行队列操作效率的要求。

对于 RR 和 FIFO，进程主要按照进入运行队列的顺序执行，使用双向链表即可在 $O(1)$ 时间内完成队尾插入、队首选择和指定节点删除。

对于 Stride，每次调度都需要找到 stride 值最小的进程。如果使用普通链表，需要遍历整个运行队列，选择操作的时间复杂度为 $O(n)$。使用斜堆后，可以在 $O(1)$ 时间内取得堆顶的最小元素，插入和删除操作的均摊时间复杂度为 $O(\log n)$。

因此，在运行队列中同时预留两种数据结构，可以使各调度算法根据自身的选择规则使用合适的数据结构。

#### 4\.2\.3\.3 调度器框架函数分析

Lab6 的调度器框架主要通过 `sched_init()`、`wakeup_proc()` 和 `schedule()` 三个函数完成调度器初始化、进程唤醒和进程调度。

**（1）\`sched\_init\(\)\`：初始化调度器**

```Plain Text
void sched_init(void)
{
    list_init(&timer_list);

    sched_class = &SCHED_CLASS;

    rq = &__rq;
    rq->max_time_slice = MAX_TIME_SLICE;
    sched_class->init(rq);

    cprintf("sched class: %s\n", sched_class->name);
}
```

Lab5 的调度过程直接依赖全局进程链表，因此不需要单独初始化调度类。Lab6 引入独立运行队列和调度类后，需要首先确定当前使用的调度算法，再调用其 `init()` 接口完成运行队列初始化。

本次实验中，我们进一步将调度类的选择设置为编译时参数 `SCHED_CLASS`，便于后续切换不同算法进行测试。

**（2）\`wakeup\_proc\(\)\`：唤醒进程**

```Plain Text
if (proc->state != PROC_RUNNABLE)
{
    proc->state = PROC_RUNNABLE;
    proc->wait_state = 0;

    if (proc != current)
    {
        sched_class_enqueue(proc);
    }
}
```

Lab5 中的 `wakeup_proc()` 只需要修改进程状态并清除等待标志，因为调度器会遍历全局进程链表寻找可运行进程。

Lab6 中增加了 `sched_class_enqueue(proc)` 操作。由于调度器已经改为从独立运行队列中选择进程，因此被唤醒的进程还需要加入运行队列，否则即使其状态已经变为 `PROC_RUNNABLE`，也无法被调度器选中。

这里通过 `proc != current` 避免将当前正在执行的进程提前加入运行队列。同时，`sched_class_enqueue()` 内部还会排除空闲进程 `idleproc`。

**（3）\`schedule\(\)\`：执行进程调度**

Lab5 中的 `schedule()` 通过遍历 `proc_list` 直接寻找下一进程。为了适配 Lab6 的调度框架，我们将原有的进程选择逻辑修改为调用统一调度接口。

在 `kern/schedule/sched.c` 中，修改后的核心代码如下，省略了用于性能统计的条件编译部分。

```Plain Text
void schedule(void)
{
    bool intr_flag;
    local_intr_save(intr_flag);

    assert(current != NULL);
    current->need_resched = 0;

    if (current->state == PROC_RUNNABLE)
        sched_class_enqueue(current);

    struct proc_struct *next = sched_class_pick_next();

    if (next != NULL)
        sched_class_dequeue(next);
    else
        next = idleproc;

    assert(next != NULL && next->state == PROC_RUNNABLE);

    next->runs++;

    if (next != current)
        proc_run(next);

    local_intr_restore(intr_flag);
}
```

首先，保存并关闭本地中断，保证单核环境下运行队列操作的完整性，随后清除当前进程的重新调度标志。

如果当前进程仍然处于 `PROC_RUNNABLE` 状态，说明其仍然需要继续执行，因此将其重新加入运行队列。对于已经阻塞或退出的进程，则跳过入队操作。

接下来，通过 `sched_class_pick_next()` 选择下一进程，并将选中的进程从运行队列中移除。如果运行队列为空，则选择 `idleproc` 执行。

最后，更新进程被调度的次数，并在 `next != current` 时调用 `proc_run()` 完成实际的上下文切换。

这里先将当前进程重新入队，再选择下一进程，可以正确处理系统中只有一个普通可运行进程的情况。此时调度器能够再次选中当前进程，避免不必要的空闲进程切换。

经过上述修改，`schedule()` 只负责组织调度过程，具体的入队方式、出队方式和进程选择规则均由调度类决定。

#### 4\.2\.3\.4 调度算法切换机制

在现有调度框架下，添加一种新的调度算法主要需要完成以下三个步骤。

**（1）实现新的调度类**

以本次实验扩展实现的 FIFO 调度算法为例，在 `kern/schedule/sched_fifo.c` 中分别实现五个调度接口，并定义对应的调度类。

```Plain Text
struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = FIFO_init,
    .enqueue = FIFO_enqueue,
    .dequeue = FIFO_dequeue,
    .pick_next = FIFO_pick_next,
    .proc_tick = FIFO_proc_tick,
};
```

**（2）声明新的调度类**

在 `kern/schedule/default_sched.h` 中增加相应的外部声明，使通用调度框架能够访问该调度类。

```Plain Text
extern struct sched_class default_sched_class;
extern struct sched_class stride_sched_class;
extern struct sched_class fifo_sched_class;
```

如果新的调度算法需要额外的进程属性或运行队列信息，还需要相应扩展 `proc_struct` 或 `run_queue`，并完成新增字段的初始化。

**（3）选择需要使用的调度算法**

为了方便多个调度算法之间的切换，我们在 Makefile 中建立调度算法名称与调度类之间的映射关系。

```Plain Text
SCHED ?= fifo

SCHED_CLASS_rr := default_sched_class
SCHED_CLASS_stride := stride_sched_class
SCHED_CLASS_fifo := fifo_sched_class
SCHED_CLASS_sjf := sjf_sched_class
SCHED_CLASS_hrrn := hrrn_sched_class
SCHED_CLASS_priority := priority_sched_class

CFLAGS += -DSCHED_CLASS=$(SCHED_CLASS_$(SCHED))
```

例如，当执行以下命令选择 Stride 调度算法时：

```Plain Text
make SCHED=stride
```

编译器会将 `SCHED_CLASS` 定义为 `stride_sched_class`，因此 `sched_init()` 中的绑定语句就等价于：

```Plain Text
sched_class = &stride_sched_class;
```

此后，进程唤醒、进程调度和时钟中断所调用的调度接口都会自动指向 Stride 对应的实现。

通过这种编译时选择机制，可以避免每次测试不同调度算法时手动修改 `sched.c`。同时，由于各种调度算法使用相同的接口，新增或切换调度策略时，原有的进程创建、中断处理、进程阻塞以及上下文切换逻辑均可以继续复用，从而降低不同内核模块之间的耦合程度。

下面是整理好的 **4\.3 功能模块二：Round Robin 调度算法**，已删除重复内容和多余转义符，统一报告语言，并补充核心代码分析及算法适用场景与局限性，可直接复制到实验报告中。

## **4\.3 功能模块二：Round Robin 调度算法**

**负责人：** 2412103\-唐健

### **4\.3\.1 模块功能描述**

Round Robin（RR，时间片轮转）是一种典型的抢占式进程调度算法，其核心思想是将 CPU 的使用时间划分为若干时间片，并按照就绪队列中的进程排列顺序，依次为各进程分配 CPU 执行时间。

在 RR 调度算法中，新进入就绪队列的进程被插入队尾，调度器每次从队首选择一个进程执行。当进程的时间片耗尽时，时钟中断处理流程设置该进程的重新调度标志 `need_resched`，由公共调度框架完成重新调度。如果当前进程仍处于可运行状态，则将其重新加入队尾，并选择下一个就绪进程执行，从而实现多个进程之间的循环调度。

本实验中，最大时间片由 `MAX_TIME_SLICE` 定义，设置为 5 个时钟 tick。运行队列采用双向循环链表实现，通过进程控制块中的 `run_link` 维护进程之间的链接关系，通过 `proc->rq` 记录进程所属的运行队列，并使用 `proc_num` 统计队列中的进程数量。



本模块主要完成 RR 调度器的初始化、进程入队、进程出队、下一进程选择以及时间片管理，并通过 `default_sched_class` 将 RR 调度器接入统一的调度框架。

### **4\.3\.2 需要实现／修改的函数**

本模块主要涉及文件 `kern/schedule/default_sched.c`，需要实现以下五个调度接口：

```Plain Text
static void RR_init(struct run_queue *rq);
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *RR_pick_next(struct run_queue *rq);
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc);
```

**功能说明：**

上述接口遵循实验提供的 `sched_class` 调度类规范。公共调度框架负责调度时机判断、进程状态管理和进程上下文切换，而 RR 调度器负责具体的运行队列管理与进程选择策略，从而实现调度策略与调度机制的分离。

### **4\.3\.3 最终提示词**

本实验使用的最终提示词如下。由于成员 B 同时负责 RR、SJF 和 HRRN 三种调度算法，因此提示词采用统一的任务描述，并分别规定三种算法的实现要求与验收标准。

```Plain Text
# NKU 操作系统 Lab6 —— Member B 代码实现任务

## [PROMPT]

### 任务

你需要直接操作当前 NKU 操作系统 Lab6 项目，完成成员 B
（唐健，学号 2412103）负责的全部代码实现。

A 已完成前序代码迁移和公共调度框架，请以当前 Lab6 分支的
实际代码为基础。

我的任务包括：

1. 功能模块二：RR 调度算法
   - 在 kern/schedule/default_sched.c 中完成 RR 调度器。
   - 实现调度框架要求的五个接口。
   - 完成 default_sched_class 的定义和绑定。
   - 正确处理运行队列、时间片、进程入队出队及重新调度。

2. Challenge 1：SJF 调度算法
   - 实现短作业优先调度。
   - 采用非抢占式策略。
   - 正确处理服务时间、相同服务时间及进程入队顺序。

3. Challenge 1：HRRN 调度算法
   - 实现最高响应比优先调度。
   - 采用非抢占式策略。
   - 根据等待时间和预计服务时间计算响应比，
     正确处理边界情况。

SJF 和 HRRN 根据实际工程情况独立创建源文件，并完成
构建系统集成和调度算法接入。

### 操作要求

1. 直接修改项目实际源码，不要只给代码片段或建议。
2. 先检查现有代码、数据结构、函数接口及 A 已完成的调度框架。
3. 特别注意：代码中所有需要完成的位置均有包含 lab6 和
   YOUR CODE 的注释。必须找到并完成 B 职责范围内的全部
   对应位置。
4. 提交前将这些位置注释中的 YOUR CODE 替换为本人学号
   2412103，保留原有 lab6 标记及其他注释内容，不得删除标记。
5. Challenge 以及要求自行创建文件的任务不受上述占位注释
   限制，应根据实际工程独立实现。
6. 保留已有代码和其他成员的实现，不覆盖 A 的公共框架、
   FIFO，也不修改 C 的 Stride 和优先级调度模块。
7. 不擅自修改公共接口和结构体，确有必要时优先寻找局部
   解决方案。
8. 完成后实际编译、运行和测试，不允许仅检查代码就宣称通过。

## [RELY]

以当前 Lab6 仓库真实源码和老师提供的实验要求为唯一实现依据。

请自行检查并理解：

- 调度器框架及调度类定义。
- 运行队列和进程控制块。
- RR 五个接口及 default_sched_class。
- 调度算法初始化和切换入口。
- 时钟中断与时间片处理流程。
- 现有链表、斜堆及其他辅助接口。
- 项目构建配置、测试程序和评分脚本。

重点检查所有 lab6、YOUR CODE 标记，确认 B 负责的代码位置。

不得凭记忆编造函数签名、结构体字段、宏或接口，
全部以实际源码为准。

## [GUARANTEE]

必须完成以下工作：

1. 补全 RR 调度算法的全部五个接口。
2. 完成 default_sched_class，正确接入公共调度框架。
3. 完成 SJF 独立调度实现。
4. 完成 HRRN 独立调度实现。
5. 正确接入三种算法的选择和切换机制。
6. 完成 B 职责范围内所有 Lab6 标记代码，并将
   YOUR CODE 替换为 2412103。
7. 保留所有原有 Lab6 注释及其他成员代码。
8. 保证代码能够编译，调度队列和进程状态保持一致。
9. 完成对应测试，修复发现的问题。

## [SPECIFICATION]

### RR

采用时间片轮转：

- 队尾入队，队首选择。
- 正确维护运行队列和进程状态。
- 时间片递减至零时设置重新调度标志。
- 正确处理空队列、重复入队出队和时间片边界。

### SJF

采用非抢占式短作业优先：

- 优先选择预计服务时间最短的就绪进程。
- 服务时间相同时采用 FIFO。
- 明确服务时间的来源，不得假设调度器天然知道
  进程未来的运行时间。

### HRRN

采用非抢占式最高响应比优先：

R = (等待时间 + 服务时间) / 服务时间

- 每次选择时重新计算响应比。
- 选择响应比最高的进程。
- 响应比相同时采用 FIFO。
- 正确统计就绪等待时间，处理除零和计算溢出。

### 验收要求

- 分别测试 RR、SJF、HRRN。
- 使用一致的测试负载比较三种算法。
- 分析时间片、短任务优先和等待时间的影响。
- 运行项目原有 make grade，记录真实输出。
- 在 QEMU 中观察调度现象。
- 整理对应实验报告素材，包括实现说明、测试结果、
  算法优缺点和迭代记录。

最终确保 B 负责的代码完整、可编译、可运行，
且不破坏 A、C 已完成的工作。
```

### **4\.3\.4 核心代码实现与分析**

RR 调度算法的核心代码位于 `kern/schedule/default_sched.c`，在实验提供的调度框架基础上完成五个调度接口，并通过 `default_sched_class` 实现调度类的注册与绑定。

#### **（1）运行队列初始化**

```Plain Text
static void RR_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->proc_num = 0;
    rq->lab6_run_pool = NULL;
    rq->max_time_slice = MAX_TIME_SLICE;
}
```

`RR_init` 负责完成运行队列的初始化工作，主要包括：

- 使用 `list_init` 初始化双向循环链表，使运行队列处于空队列状态。

- 将 `proc_num` 设置为 0，表示当前队列中不存在就绪进程。

- 将 `lab6_run_pool` 初始化为 `NULL`。RR 调度采用链表组织进程，不需要使用额外的斜堆结构。

- 将最大时间片设置为 `MAX_TIME_SLICE`，为后续进程时间片的分配提供统一标准。

#### **（2）进程入队**

```Plain Text
static void RR_enqueue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq == rq)
        return;

    assert(proc->rq == NULL && list_empty(&proc->run_link));

    if (proc->time_slice <= 0 || proc->time_slice > rq->max_time_slice)
        proc->time_slice = rq->max_time_slice;

    list_add_before(&rq->run_list, &proc->run_link);
    proc->rq = rq;
    rq->proc_num++;
}
```

`RR_enqueue` 负责将进程加入运行队列，是实现时间片轮转的关键函数之一。

首先，通过判断 `proc->rq == rq` 检查该进程是否已在当前运行队列中，避免重复入队。随后使用断言检查进程是否处于合法的未入队状态，保证链表结构的正确性。

在时间片管理方面，当进程剩余时间片小于等于 0，或者大于运行队列规定的最大时间片时，将其重新设置为完整时间片。对于仍具有合法剩余时间片的进程，则保留原有时间片。

最后，通过 `list_add_before` 将进程插入双向循环链表的队尾，并更新 `proc->rq` 和 `proc_num`。

该实现保证了新进入就绪队列的进程以及时间片耗尽后重新入队的进程，均按照入队顺序等待下一次调度。



#### **（3）进程出队**

```Plain Text
static void RR_dequeue(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->rq != rq)
        return;

    assert(rq->proc_num > 0 && !list_empty(&proc->run_link));

    list_del_init(&proc->run_link);
    proc->rq = NULL;
    rq->proc_num--;
}
```

`RR_dequeue` 负责将指定进程从运行队列中移除。

首先检查进程是否属于当前运行队列，如果不属于，则直接返回，防止重复出队或错误删除其他运行队列中的进程。

随后通过断言检查队列进程数量及进程链表节点的有效性，并调用 `list_del_init` 将进程从链表中删除，同时重新初始化该进程的链表节点。

最后，将进程所属队列指针设置为 `NULL`，并将运行队列中的进程数量减一。

该实现保证了进程链表节点、所属队列指针以及队列进程数量三者之间的一致性。

#### **（4）选择下一个执行进程**

```Plain Text
static struct proc_struct *RR_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list))
        return NULL;

    return le2proc(list_next(&rq->run_list), run_link);
}
```

`RR_pick_next` 是 RR 调度算法的核心进程选择接口。

首先通过 `list_empty` 判断当前运行队列是否为空。如果不存在可供调度的就绪进程，则返回 `NULL`，由公共调度框架进行后续处理。

如果队列不为空，则通过 `list_next` 获取队首链表节点，并利用 `le2proc` 将链表节点转换为对应的进程控制块指针。

由于进程始终从队尾入队、从队首被选取，因此该函数能够保证就绪进程按照先进先出的顺序获得 CPU 执行机会，并配合时间片机制实现循环调度。

需要注意的是，该函数仅负责选择下一个进程，并不直接将进程从队列中删除，实际出队操作由公共调度框架调用 `RR_dequeue` 完成。

#### **（5）时间片管理**

```Plain Text
static void RR_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
        proc->time_slice--;

    if (proc->time_slice <= 0)
        proc->need_resched = 1;
}
```

`RR_proc_tick` 负责处理时钟 tick 到达时的时间片更新，是实现 RR 抢占式调度的关键。

每次时钟 tick 到达时，如果当前进程的剩余时间片大于 0，则将其减一。当时间片小于等于 0 时，将进程的 `need_resched` 标志设置为 1，通知公共调度框架当前进程需要被重新调度。

以下为最大时间片为 5 时，进程的时间片变化过程：

时间片耗尽时设置重新调度标志，由公共调度框架完成后续调度。

当公共调度函数 `schedule()` 被执行时，如果当前进程仍处于 `PROC_RUNNABLE` 状态，则将其重新加入运行队列队尾，并选择新的队首进程执行。

对于时间片已经耗尽的进程，重新入队时会获得一个新的完整时间片；对于主动让出 CPU 且时间片尚未耗尽的进程，则保留其剩余时间片。若进程因阻塞或退出而失去可运行状态，则不会按照轮转方式重新进入就绪队列。

通过上述机制，RR 调度算法能够限制单个进程连续占用 CPU 的时间，使其他就绪进程获得执行机会。

#### **（6）调度类注册与绑定**

```Plain Text
struct sched_class default_sched_class = {
    .name = "RR_scheduler",
    .init = RR_init,
    .enqueue = RR_enqueue,
    .dequeue = RR_dequeue,
    .pick_next = RR_pick_next,
    .proc_tick = RR_proc_tick,
};
```

在完成五个调度接口后，通过 `default_sched_class` 将 RR 调度算法接入公共调度框架。

`sched_class` 结构体通过函数指针封装不同调度算法的具体实现，使公共调度框架能够通过统一接口完成运行队列初始化、进程入队、进程出队、进程选择和时钟 tick 处理，而不需要关心具体调度算法的内部实现细节。

这种设计实现了调度机制与调度策略之间的解耦，有利于后续引入 FIFO、SJF、HRRN、Stride 等其他调度算法，也提高了系统的可扩展性和可维护性。

#### **（7）时间复杂度分析**

由于 RR 调度算法采用双向循环链表维护运行队列，且不需要对进程进行排序或遍历，因此各核心操作均具有较低的时间开销。

RR 的运行队列利用进程控制块中已有的链表节点维护进程，不需要额外建立排序结构。因此，RR 调度算法具有实现简单、调度开销较低的特点。

### **4\.3\.5 算法适用场景与局限性**

#### **（1）算法优点**

- **公平性较好。** 在普通 RR 调度策略下，各就绪进程按照队列顺序轮流获得 CPU，能够避免单个持续运行的进程无限期占用 CPU。

- **响应性较好。** 通过限制单个进程连续执行的时间，使其他进程能够及时获得运行机会，适合对响应时间有一定要求的系统。

- **实现简单。** 采用双向循环链表维护运行队列，进程入队、出队和选择操作的时间复杂度均为 O\(1\)。

- **无需预知服务时间。** 与 SJF 和 HRRN 等算法不同，RR 不需要提前获得进程的预计服务时间，具有较好的通用性。

#### **（2）算法局限性**

RR 调度算法的性能在很大程度上受到时间片大小的影响。

当时间片过小时，进程之间会发生频繁的调度和上下文切换，导致系统开销增加，降低 CPU 的有效利用率；当时间片过大时，RR 调度算法的行为将逐渐接近 FCFS，其他进程可能需要等待较长时间才能获得 CPU，从而影响系统的响应性能。

此外，RR 调度算法不考虑进程的预计服务时间或优先级，无法针对短作业进行优化，也不能保证平均等待时间和平均周转时间最小。

在长短任务混合的情况下，短任务可能需要等待其他长任务完成各自的时间片后才能执行，因此其平均等待时间可能高于 SJF 等针对短作业进行优化的调度算法。

#### **（3）适用场景**

RR 调度算法适用于分时操作系统、交互式系统以及需要在多个同等优先级进程之间公平分配 CPU 时间的场景。

本实验通过实现 RR 调度算法，在统一调度框架下完成了基于时间片的抢占式进程调度策略，为后续实现和比较 SJF、HRRN、Stride 等调度算法奠定了基础。

**整理说明：** 本节依据你提供的实际代码撰写，未编造 `make grade` 输出或 QEMU 测试数据。测试结果应根据实际运行记录在第五章中进一步展示和分析。

## 4\.4 功能模块三：Stride Scheduling 调度算法

**负责人：****2412566－曹子衿**

### 4\.4\.1 模块功能描述



Lab5 中我负责的 `do_fork()` 在建立父子关系后调用 `wakeup_proc()`。当时只要把子进程的状态改为 `PROC_RUNNABLE`，`schedule()` 遍历进程链表时就能找到它。本次实验中，子进程还要加入运行队列。采用 Stride 时，父进程已经运行了一段时间，刚创建的子进程应该从哪个 stride 值开始和它比较？



我先按手册实现斜堆和五个调度接口，再结合 `fork`、`waitpid` 和 `yield` 检查进程重新入队时的取值。`lab6_priority` 表示权重，`lab6_stride` 记录进程历次被选中后累加的值。调度器每次选取累计值最小的进程，权重越大，每次增加的步长越小。各进程的最大时间片仍为 5 ticks。



### 4\.4\.2 需要实现／修改的函数



主要实现位于 `kern/schedule/default_sched_stride.c`。`sched.h` 和 `sched.c` 中另外增加了运行队列的虚拟时间和进程首次就绪、阻塞唤醒时调用的可选接口。



```C
static int proc_stride_comp_f(void *a, void *b);
static void stride_init(struct run_queue *rq);
static void stride_enqueue(struct run_queue *rq, struct proc_struct *proc);
static void stride_dequeue(struct run_queue *rq, struct proc_struct *proc);
static struct proc_struct *stride_pick_next(struct run_queue *rq);
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc);
static void stride_admit(struct run_queue *rq, struct proc_struct *proc);
```



|调用位置|本次操作|操作完成后的状态|
|---|---|---|
|`sched_init()`|`stride_init` 初始化链表头、斜堆和时间片上限|堆根为 `NULL`，`proc_num` 和 `lab6_stride_v` 均为 0|
|`wakeup_proc()`|`stride_admit` 取当前基准值，再由 `stride_enqueue` 入堆|新建或唤醒的进程从当前基准值开始竞争|
|`schedule()` 重新排入当前进程|`stride_enqueue` 保留累计值和有效剩余时间片|PCB 归属与堆中节点、队列计数一致|
|`schedule()` 选取下一进程|`stride_pick_next` 更新选中者，`stride_dequeue` 随即移除该节点|运行者已脱离队列，下一次比较使用更新后的值|
|时钟中断|`stride_proc_tick` 对正的剩余时间片减一|到零时置 `need_resched`，已有的调度请求保留|



### 4\.4\.3 最终提示词



我把斜堆操作和调度类的接入分开写。第一步直接给 PCB 设置 stride，检查节点和计数。第二步把这几个函数交给 `schedule()` 调用，再用用户程序检查实际选用的调度类。两份 Prompt 中的 P1 指第一步，P2 指第二步。下面保留实际使用的正文，重复的环境和提交约定放在一起。



**共同约定**



```Plain Text
我负责 OS_Project 的 Lab6 成员 C。团队仓库是 lab6/，代码根目录是 lab6/code/，后续 kern/、libs/、user/、tools/ 均相对代码根目录。每次处理我发出的这一项。实施类 Prompt 直接修改对应文件。

按根 AGENTS.md 核对实际 Issue、Owner、任务分支和本项验收。课程依据取 docs/lab6/guide.md，组内职责取 docs/lab6/Lab6分工说明.md 第三、四节，A/B 实现以本地 lab6 代码为准。复用项目已有 Docker + Ubuntu 22.04 + linux/amd64 环境，目标是 RV64。进入环境可从项目根执行 bash scripts/bootstrap.sh shell，再进入 /workspaces/os-project/lab6/code。

每步给出改动文件、验证命令、退出码、关键输出与日志路径，注明代码版本、策略和负载；尚未完成的运行验证写 NOT VERIFIED。保留课程标记，提交前将本人负责区域的 YOUR CODE 换为本人确认的学号。按 prompts/README.md 将实际发送的重要 Prompt 归档到 prompts/experiments/lab06/。
```



第二步起，末段中的“本人确认的学号”补为“本人确认的学号2412566”。



**（1）比较函数与斜堆**



```Plain Text
[PROMPT]

在 kern/schedule/default_sched_stride.c 的 lab6 function3 区域实现 proc_stride_comp_f、stride_init、stride_enqueue、stride_dequeue。先把比较和队列做成可复用的底层，再交给下一步完成调度类。

[RELY]

读 libs/skew_heap.h、sched.h、proc.h 和 tools/test_lab6.c。比较器参数指向 PCB 内嵌的 lab6_run_pool 节点。skew_heap_merge 明确判断 comp(a,b) == -1；insert/remove 都返回新根。评分器会用清零的测试队列和 PCB 直接调用回调。

[GUARANTEE]

交付上述四个函数和本文件中的 BIG_STRIDE。在容器中编译 make obj/kern/schedule/default_sched_stride.o。用一例入队、出队说明堆根、proc->rq、proc_num、time_slice 如何变化。

[SPECIFICATION]

取 BIG_STRIDE = 0x7fffffffU。比较时先求 uint32_t 模差，再按半区间决定先后，结果规范化为 -1、0、1。写明逻辑跨度严格小于 2^31 的前提；相差半圈时方向有歧义。举例检查升序、相等、0xfffffff0 与 0x00000010 两个方向的比较。

init 建立空斜堆、链表头、零计数和有效最大时间片。enqueue 将 PCB 自身节点插入堆中，保存返回的根，设置归属并增加计数；保留有效剩余时间片，零或越界时补至队列上限。同一队列重复入队保持原状态；再次入队延续进程累计 stride。dequeue 按指定节点移除，写回根，清归属、减计数并复位脱离的节点。检查根、非根和最后一个节点的移除结果。
```



**（2）进程选择、时钟节拍与调度类**



```Plain Text
[PROMPT]

在 P1 的队列层上实现 stride_pick_next、stride_proc_tick 和 stride_sched_class，使用已有 SCHED=stride 入口构建并启动用户程序 priority。

[RELY]

A 的 schedule() 将可运行的 current 重新入队，调用 pick_next，随后立即 dequeue(next)，需要时调用 proc_run。idleproc 由框架处理。新 PCB 默认权重为 1，lab6_set_priority 将零归为 1。原版测试精确匹配 "stride_scheduler"。

[GUARANTEE]

导出 struct sched_class stride_sched_class，绑定五个回调。说明一次调度中谁取堆根、谁更新被选进程、谁移除节点。给出启动类名和 priority 入口两行实际串口输出。

[SPECIFICATION]

空堆返回 NULL。非空时返回堆根 PCB，仅给选中者累加一次步长；pick_next 保持归属和计数。更新键后框架立即移除该根，这两步之间不会再次按堆序选择。有效权重至少为 1，步长取 BIG_STRIDE / 有效权重，商为零时取 1。累计值按 uint32_t 回绕。指出整数截断和步长下限对极大权重比例的影响。

tick 对正时间片减一，到零设置 need_resched；已为零时保持零，保留已有重调度请求。运行 make build-priority SCHED=stride，再用 qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img 启动。确认 sched class: stride_scheduler 及 priority 程序入口。
```



后续验证中发现，第一份 Prompt 规定了比较时两个逻辑值的差必须小于 $2^{31}$，却漏掉了新建进程和睡眠后被唤醒的进程如何满足这个条件。补充的动态入场 Prompt 及两份测试 Prompt 见附录一。



### 4\.4\.4 核心代码实现与分析



**（1）从斜堆节点取得 PCB。** `rq->lab6_run_pool` 指向堆根，`proc->lab6_run_pool` 是 PCB 内嵌的节点。`skew_heap_merge()` 传入的是两个节点的地址，我用 `le2proc` 取得相应进程。这里还有一个容易漏掉的细节，`libs/skew_heap.h` 中直接判断 `comp(a, b) == -1`，因此比较结果要统一为 −1、0、1。



```C
static int proc_stride_comp_f(void *a, void *b)
{
    struct proc_struct *pa = le2proc(a, lab6_run_pool);
    struct proc_struct *pb = le2proc(b, lab6_run_pool);
    uint32_t diff = pa->lab6_stride - pb->lab6_stride;

    if (diff == 0)
        return 0;
    return diff < 0x80000000U ? 1 : -1;
}
```



入队时，`stride_enqueue()` 跳过同一队列中的重复入队，检查进程已脱离其他队列，再把非正或超过上限的时间片补到 5。比如进程还剩 2 ticks 就主动让出 CPU，再次入队时保留这 2 ticks。



```C
rq->lab6_run_pool = skew_heap_insert(rq->lab6_run_pool,
                                    &proc->lab6_run_pool, proc_stride_comp_f);
proc->rq = rq;
rq->proc_num++;
```



`stride_dequeue()` 按指定节点删除。若该进程不属于当前队列，函数直接返回。删除后需要写回合并得到的根指针，最后一个节点移除后该指针为 `NULL`。此时只复位节点的三个指针，PCB 中已累计的 stride 仍然保留。



```C
rq->lab6_run_pool = skew_heap_remove(rq->lab6_run_pool,
                                    &proc->lab6_run_pool, proc_stride_comp_f);
proc->rq = NULL;
rq->proc_num--;
skew_heap_init(&proc->lab6_run_pool);
```



**（2）一次调度中 stride 在哪里更新。** 在 `schedule()` 的关中断区间内，仍然可运行的普通进程先重新入队。`stride_pick_next()` 从堆根取得 PCB，把增加步长前的值保存到 `lab6_stride_v`，再给选中的进程累加一次步长。



```C
static struct proc_struct *stride_pick_next(struct run_queue *rq)
{
    if (rq->lab6_run_pool == NULL)
        return NULL;

    struct proc_struct *proc = le2proc(rq->lab6_run_pool, lab6_run_pool);
    rq->lab6_stride_v = proc->lab6_stride;
    uint32_t weight = proc->lab6_priority ? proc->lab6_priority : 1U;
    uint32_t step = BIG_STRIDE / weight;
    if (step == 0)
        step = 1;

    /* schedule() immediately dequeues this root before another selection.
     * Only its key changes here; membership and count belong to dequeue().
     */
    proc->lab6_stride = (uint32_t)(proc->lab6_stride + step);
    return proc;
}
```



此时根节点的值可能已经大于子节点。紧接着框架执行 `sched_class_dequeue(next)`，移除的正是这个根。删除根时只合并左右两棵子堆，两棵子堆内部的次序没有变化。这里依赖 `pick_next → dequeue` 的调用顺序，如果更新后直接进行第二次选择，第一次返回的进程还会留在堆顶。



`stride_proc_tick()` 只处理时间片。时间片到零时，内核在返回用户态前检查 `need_resched` 并调用 `schedule()`。即使再次选中 `current`，它的 stride 也已增加一次，此时 `next == current`，框架跳过 `proc_run()`。因此，统计进程被选中的次数和实际被切入的次数会得到不同的结果。



```C
static void stride_proc_tick(struct run_queue *rq, struct proc_struct *proc)
{
    if (proc->time_slice > 0)
        proc->time_slice--;
    if (proc->time_slice == 0)
        proc->need_resched = 1;
}

struct sched_class stride_sched_class = {
    .name = "stride_scheduler",
    .init = stride_init,
    .enqueue = stride_enqueue,
    .dequeue = stride_dequeue,
    .pick_next = stride_pick_next,
    .proc_tick = stride_proc_tick,
    .admit = stride_admit,
};
```



**（3）最大、最小 stride 之差。** 先按手册中的固定进程集合讨论，暂时把 stride 看作不会回绕的整数。设各进程步长固定，最大步长为 $P=\mathrm{PASS\_MAX}$，初始时各进程从相同的值开始，或初始跨度已不超过 $P$。假设某轮调度前最小值为 $m$，最大值为 $M$，满足 $M-m\le P$。



本轮只把一个最小值改为 $m+s$，其中 $1\le s\le P$。其余值仍在 $[m,M]$ 内，更新后最大值至多为 $\max(M,m+s)\le m+P$，最小值至少为 $m$。因此新一轮的最大值和最小值之差仍不超过 $P$。并列最小的进程中选取任意一个，这个推导都成立。



**（4）32 位下的取值与回绕。** 模差能区分先后的条件是两个逻辑值的距离严格小于 $2^{31}$。恰好相差 $2^{31}$ 时，两个方向相减都得到 `0x80000000`。本次实现允许最小权重为 1，此时步长最大，等于 `BIG_STRIDE`，所以取值范围为 $1\le \mathrm{BIG\_STRIDE}\le 2^{31}-1$。我取上限 `0x7fffffffU`，给整数除法保留较大的区分范围。



以第 5\.5 节的回绕测试为例，PID 101、102、103 保存的值依次为 `0xfffffff0`、`0x10`、`0x20`。后两个值已经跨过了 32 位上界。101 减 102 得到 `0xffffffe0`，比较函数返回 −1，先选 101。权重为 2 时，101 加上 `0x3fffffff` 后低 32 位为 `0x3fffffef`。出队再入队，下一轮选到 102。



**（5）权重与长期份额。** 设进程 $i$ 的初值为 $K_i(0)$，每次步长为 $s_i$，经过若干轮共被选中 $n_i$ 次，则它的逻辑累计值为 $K_i(0)+n_i s_i$。若两个进程持续就绪、权重固定，前面的差值上界说明 $n_i s_i-n_j s_j$ 始终有界。两者运行得足够久时，这部分差值相对于累计值越来越小，因而



$\frac{n_i}{n_j}\longrightarrow\frac{s_j}{s_i}
\approx\frac{w_i}{w_j}.$



这里的 $w_i$ 为有效权重。两进程每次都用满相同长度的时间片时，调度次数之比可以换算为 CPU 时间之比。提前 `yield` 或阻塞时，已加的步长仍然保留，一次选择实际运行的时间就可能短于一个完整时间片。另一个偏差来自整数除法。零权重按 1 计算，商为零时取步长 1，多个很大的权重可能对应同一步长。



### 4\.4\.5 实现迭代过程



**（1）从固定队列到新建进程。** 第一版通过了原版评分和固定队列的回绕测试。再看前面跨度的证明，其中每一轮都只修改了一个最小值。`fork` 会直接加入一个初值为 0 的进程，这一步没有包含在推导中。



我用一个只有两个进程的例子复现了这个问题。让权重为 1 的 PID 100 连续被选两次，第二次选择前它的值为 `0x7fffffff`，增加步长后为 `0xfffffffe`。此时 100 正在运行，斜堆为空。旧版将新进程 101 以 0 入堆。100 重新入队后，比较器看到的 `0xfffffffe - 0` 与跨过回绕点、相距 2 的情形相同，又选到了 100。按 64 位参考值，此轮应选刚就绪的 101。



**（2）区分唤醒和重新排队。** 两种情况下 `proc->rq` 都可能为 `NULL`，在 `stride_enqueue()` 中仅凭这个字段无法判断进程从哪里来。我在 `wakeup_proc()` 中进程状态实际改变的分支增加了 `admit` 回调。首次就绪和阻塞唤醒时，Stride 在入堆前执行下面的赋值。



```C
static void stride_admit(struct run_queue *rq, struct proc_struct *proc)
{
    proc->lab6_stride = rq->lab6_stride_v;
}
```



设 $V$ 为上一次选中进程增加步长前的逻辑值，$B=2^{31}-1$。初始 $V=0$。新建和被唤醒的进程从 $V$ 开始，睡眠期间不累计补偿。时间片用完和主动让出 CPU 都经过 `schedule()` 的普通入队路径，保留原来的累计值。最后一个节点出队或空堆选择时，$V$ 也保留。



这样，把正在运行且可能重新入队的进程也算在内，所有参与比较的值都在 $[V,V+B]$ 内。下一次选中最小值 $m$ 后，$V$ 更新为 $m$，其余进程的值介于 $m$ 和原来的 $V+B$ 之间，选中者的新值至多为 $m+B$。修改权重只影响下一次增加的步长，上界仍为 $B$。这里选择唤醒时对齐 $V$，是我们为本次单核运行队列采用的处理方式。



**（3）复测。** 我在相同的事件序列下分别运行 `cc307f5` 和 `92ee81c`。旧版 PID 101 的期望值为 2147483647，实际值为 0。修复后两者一致，整组测试的 74 次选择均通过检查。真实内核中再让父进程通过 `waitpid` 阻塞，检查子进程首次就绪和父进程被唤醒时各自的 `key` 与 `V`。具体输出见第 5\.5 节。



## 4\.5 Challenge 1：实现其他基本调度算法

### 4\.5\.1 扩展目标与公共约定

**负责人：** 2412266\-杨滢

在完成 RR 和 Stride 调度算法的基础上，我们进一步实现了 FIFO、SJF、HRRN 和优先级调度算法，分别从进程到达顺序、预计运行时间、等待时间以及优先级等角度研究不同调度策略对系统性能的影响。

为了便于各调度算法的独立实现与性能比较，我们约定以下几点：

- **统一调度接口。** 各算法均按照 `struct sched_class` 定义的五个接口进行实现，并分别定义独立的调度类。

- **统一算法切换方式。** 通过 Makefile 中的 `SCHED` 参数选择调度算法，复用已有的进程管理、中断处理和上下文切换机制。

- **统一测试负载。** 设置等长任务、长短任务混合、不同到达时间和不同优先级等测试场景。

- **统一统计指标。** 通过 `SCHED_STATS` 参数开启调度统计功能，记录进程的周转时间、等待时间、响应时间、CPU 运行时间及实际切换次数等信息。

### 4\.5\.2 FIFO／FCFS 调度算法

**负责人：** 2412266\-杨滢

#### **（1）算法原理与功能规格**

FIFO（First In First Out，先进先出）调度算法，也称为 FCFS（First Come First Served，先来先服务），其基本思想是按照进程进入就绪队列的先后顺序分配 CPU，优先选择最早进入就绪队列的进程执行。

本次实验采用非抢占式 FIFO 调度策略。调度器使用双向循环链表维护运行队列，当一个进程进入就绪状态时，将其插入队列尾部；当系统需要进行调度时，则选择队首进程，并将其从运行队列中移除，交由 CPU 执行。

进程获得 CPU 后，可以持续运行，直到主动让出 CPU、因等待某个事件而阻塞或者执行结束。在此期间，即使有新的进程进入就绪队列，当前进程也不会因新进程的到达或时间片耗尽而被强制切换。

当进程主动让出 CPU 时，如果其仍然处于可运行状态，则重新加入运行队列尾部；当进程发生阻塞时，暂时退出调度竞争，待其被唤醒后重新加入队尾；当进程执行结束时，则不再参与后续调度。

FIFO 与 RR 在运行队列的组织方式上较为相似，两者均采用队尾插入、队首选择的方式维护进程的执行顺序。二者的主要区别在于是否采用时间片抢占机制。RR 通过限制进程连续占用 CPU 的时间实现轮转调度，而 FIFO 的调度顺序主要由进程进入就绪队列的先后顺序以及主动释放 CPU 的时机决定。

#### **（**2）涉及文件、函数与数据结构

本次实验在 `kern/schedule/` 目录下新增 `sched_fifo.c` 文件，用于独立实现 FIFO 调度算法，并通过已有的调度类接口接入通用调度框架。

涉及的主要文件如下。

需要实现的函数及调度类如下。

```Plain Text
static void FIFO_init(struct run_queue *rq);

static void FIFO_enqueue(struct run_queue *rq,
                         struct proc_struct *proc);

static void FIFO_dequeue(struct run_queue *rq,
                         struct proc_struct *proc);

static struct proc_struct *FIFO_pick_next(struct run_queue *rq);

static void FIFO_proc_tick(struct run_queue *rq,
                           struct proc_struct *proc);

struct sched_class fifo_sched_class;
```

由于 FIFO 只需要维护进程进入就绪队列的先后顺序，因此可以直接复用 Lab6 已经提供的双向循环链表，无须为 FIFO 单独增加进程属性或设计新的队列结构。

主要使用的数据结构及字段如下。

#### （3）实际使用的提示词

```Plain Text
[PROMPT]

请基于现有的 RISC-V ucore Lab6 调度器框架，实现 Challenge 1
中的 FIFO/FCFS（先来先服务）调度算法。

采用非抢占式 FIFO 调度策略，在 kern/schedule/ 目录下
新增独立的 sched_fifo.c 文件，实现完整的调度类接口，
使 FIFO 能够与 RR、Stride 等调度算法共用现有调度框架。

[RELY]

1. kern/schedule/sched.h
   - struct sched_class 定义了统一调度接口。
   - struct run_queue 提供 run_list、proc_num、
     max_time_slice 和 lab6_run_pool 等字段。

2. kern/process/proc.h
   - struct proc_struct 中已经包含 run_link、rq、
     state、time_slice、need_resched 等字段。
   - PROC_RUNNABLE 表示进程具备运行条件。
   - le2proc() 可以将链表节点转换为进程控制块指针。

3. libs/list.h
   可以使用以下双向循环链表操作接口：
   - list_init()
   - list_add_before()
   - list_del_init()
   - list_next()
   - list_empty()

4. kern/schedule/sched.c
   已经提供统一的调度框架。
   schedule() 负责当前进程重新入队、选择下一进程、
   选中进程出队以及上下文切换。
   wakeup_proc() 负责将被唤醒的进程加入运行队列。
   sched_class_proc_tick() 负责传递时钟节拍。

5. 可以使用 assert() 检查运行队列及进程状态的一致性。

[GUARANTEE]

1. 保持现有 struct sched_class 和 struct run_queue 接口一致。
2. FIFO 必须采用非抢占式调度策略。
3. 不修改 RR 和 Stride 对应的算法实现文件。
4. 不改变已有的进程创建、阻塞、退出和上下文切换逻辑。
5. 保证 run_link、rq 和 proc_num 等队列状态始终一致。
6. 空闲进程 idleproc 不加入普通运行队列。
7. 不允许重复入队或从错误的运行队列中删除进程。
8. 保证系统时钟能够正常运行，不影响 ticks 的更新。
9. FIFO 的时钟处理函数不能清除已有的重新调度请求。

[SPECIFICATION]

一、实现 FIFO_init()

初始化运行队列的双向循环链表，将 proc_num 设置为 0，
将 lab6_run_pool 设置为 NULL，并初始化最大时间片参数。

二、实现 FIFO_enqueue()

检查进程处于 PROC_RUNNABLE 状态，且尚未属于其他运行队列。
使用 list_add_before() 将进程插入运行队列尾部，
设置 proc->rq，并增加 rq->proc_num。

三、实现 FIFO_dequeue()

检查进程确实属于当前运行队列，且队列进程数量大于 0。
使用 list_del_init() 删除进程节点并重新初始化该节点，
将 proc->rq 设置为 NULL，减少 rq->proc_num。

四、实现 FIFO_pick_next()

如果运行队列为空，返回 NULL。
否则取得运行队列的第一个链表节点，
通过 le2proc() 获得对应的进程控制块并返回。
该函数只负责选择进程，具体出队操作由通用框架完成。

五、实现 FIFO_proc_tick()

由于 FIFO 采用非抢占式调度，因此时钟节拍到达时
不减少 time_slice，也不因时间片耗尽设置 need_resched。
保留其他途径已经设置的调度请求。

六、定义 fifo_sched_class

调度类名称设置为 FIFO_scheduler，
将上述五个接口分别绑定到对应的函数指针。
在 default_sched.h 中添加外部声明，
通过 Makefile 中的 SCHED=fifo 参数支持算法切换。

七、测试要求

1. 验证空队列初始化及进程数量维护。
2. 验证多个进程按照进入就绪队列的先后顺序执行。
3. 验证进程连续运行多个时钟周期时不会被时间片抢占。
4. 验证进程主动调用 yield() 后重新排到队尾。
5. 验证进程阻塞、唤醒和退出时的队列状态。
6. 验证重复入队和错误队列出队的边界情况。
7. 使用不同工作负载记录等待时间、周转时间、
   响应时间、吞吐量及实际进程切换次数。
```

#### （4）核心实现与分析

在 `kern/schedule/sched_fifo.c` 中，FIFO 调度算法的实现如下。

1. **初始化运行队列 ****`FIFO_init()`**

```Plain Text
static void FIFO_init(struct run_queue *rq)
{
    list_init(&rq->run_list);
    rq->lab6_run_pool = NULL;
    rq->proc_num = 0;
    rq->max_time_slice = MAX_TIME_SLICE;
}
```

首先通过 `list_init()` 初始化双向循环链表，使链表头的前驱和后继指针均指向自身，表示当前运行队列为空。

随后将进程数量 `proc_num` 设置为 0。由于 FIFO 使用链表组织进程，因此将斜堆根节点指针 `lab6_run_pool` 设置为 `NULL`。

虽然 FIFO 不依赖时间片进行抢占，但仍然对 `max_time_slice` 进行初始化，以保持公共运行队列各字段具有确定的初始状态。

2. **进程入队 ****`FIFO_enqueue()`**

```Plain Text
static void FIFO_enqueue(struct run_queue *rq,
                         struct proc_struct *proc)
{
    assert(proc != idleproc && proc->state == PROC_RUNNABLE);
    assert(proc->rq == NULL && list_empty(&proc->run_link));

    list_add_before(&rq->run_list, &proc->run_link);

    proc->rq = rq;
    rq->proc_num++;
}
```

FIFO 调度算法要求先进入就绪队列的进程优先执行，因此新加入的进程应当插入队列尾部。

在 ucore 的双向循环链表中，链表头节点的前驱节点就是队尾节点。因此，调用 `list_add_before()` 将新节点插入链表头之前，即可完成队尾插入操作。

假设运行队列中已经存在进程 A 和 B，此时进程 C 进入就绪状态，则链表变化如下。

```Plain Text
插入前：

run_list ⇄ A ⇄ B ⇄ run_list
           ↑   ↑
          队首 队尾

插入进程 C 后：

run_list ⇄ A ⇄ B ⇄ C ⇄ run_list
           ↑       ↑
          队首     队尾
```

在插入之前，使用两条断言检查进程是否具备入队条件。

第一条断言保证空闲进程不会进入普通运行队列，并且只有处于 `PROC_RUNNABLE` 状态的进程才能参与调度。

第二条断言检查进程当前是否已经属于某个运行队列，同时检查其链表节点是否处于独立状态，避免重复入队导致链表结构被破坏。

完成插入后，还需要同步更新 `proc->rq` 和 `rq->proc_num`，使进程记录的队列归属与实际链表状态保持一致。

3. **进程出队 ****`FIFO_dequeue()`**

```Plain Text
static void FIFO_dequeue(struct run_queue *rq,
                         struct proc_struct *proc)
{
    assert(proc->rq == rq && !list_empty(&proc->run_link));
    assert(rq->proc_num > 0);

    list_del_init(&proc->run_link);

    proc->rq = NULL;
    rq->proc_num--;
}
```

当调度器选中某个进程执行时，需要将其从等待运行的进程集合中移除。

首先检查该进程是否确实属于当前运行队列，以及队列中的进程数量是否大于 0，随后使用 `list_del_init()` 删除对应节点。

这里选择 `list_del_init()`，是因为同一个进程在其生命周期中可能多次进入和离开运行队列。该函数在删除节点的同时，还会重新初始化节点的前驱和后继指针，使其恢复到独立状态。

因此，当该进程后续主动让出 CPU 或者从阻塞状态被唤醒时，就能够再次通过入队函数中的状态检查，重新加入运行队列。

最后，将 `proc->rq` 设置为 `NULL`，并减少队列中的进程数量。

4. **选择下一进程 ****`FIFO_pick_next()`**

```Plain Text
static struct proc_struct *FIFO_pick_next(struct run_queue *rq)
{
    if (list_empty(&rq->run_list)) {
        assert(rq->proc_num == 0);
        return NULL;
    }

    return le2proc(list_next(&rq->run_list), run_link);
}
```

由于进程始终按照进入就绪队列的顺序从队尾插入，因此链表头之后的第一个节点就是等待时间最久的进程。

当运行队列非空时，首先通过 `list_next(&rq->run_list)` 取得队首节点，再使用 `le2proc()` 根据 `run_link` 在进程控制块中的位置获得对应的 `proc_struct` 指针。

当运行队列为空时，返回 `NULL`，由通用调度框架选择 `idleproc` 执行。

该函数只负责确定下一进程，实际的出队操作由 `schedule()` 调用 `FIFO_dequeue()` 完成。这样可以避免同一节点被重复删除。

由于队首节点可以直接获得，因此该操作的时间复杂度为 $O(1)$。

5. **处理时钟节拍 ****`FIFO_proc_tick()`**

```Plain Text
static void FIFO_proc_tick(struct run_queue *rq,
                           struct proc_struct *proc)
{
    (void)rq;
    (void)proc;
}
```

这一部分是 FIFO 与 RR 调度算法在实现上的关键区别。

在 RR 调度算法中，每次时钟中断都会减少当前进程的剩余时间片，当时间片耗尽时设置 `need_resched`，从而使其他进程获得执行机会。

而 FIFO 采用非抢占式调度策略，当前进程能够持续执行，直到主动让出 CPU、阻塞或退出。因此，时钟中断发生时，无须减少其剩余时间片，也无须额外设置重新调度标志。

这里将 `FIFO_proc_tick()` 实现为空操作，同时保留该接口，使 FIFO 能够正常接入统一调度框架。

还需要注意，不能直接在该函数中执行以下操作：

```Plain Text
proc->need_resched = 0;
```

因为重新调度请求也可能由进程主动调用 `yield()` 等其他途径产生。如果每次时钟中断都强制清除该标志，就可能导致已经产生的调度请求丢失。

因此，保持原有调度状态不变，既能够实现 FIFO 的非抢占特性，又能够保留进程主动让出 CPU 的能力。

6. **定义 FIFO 调度类并接入调度框架**

```Plain Text
struct sched_class fifo_sched_class = {
    .name = "FIFO_scheduler",
    .init = FIFO_init,
    .enqueue = FIFO_enqueue,
    .dequeue = FIFO_dequeue,
    .pick_next = FIFO_pick_next,
    .proc_tick = FIFO_proc_tick,
};
```

完成上述五个接口后，将其分别绑定到 `fifo_sched_class` 对应的函数指针中，并在 `default_sched.h` 中增加外部声明。

```Plain Text
extern struct sched_class fifo_sched_class;
```

随后通过以下命令选择 FIFO 调度算法。

```Plain Text
make clean
make SCHED=fifo
make qemu SCHED=fifo
```

启动后，内核输出：

```Plain Text
sched class: FIFO_scheduler
```

说明通用调度框架已经成功绑定 FIFO 调度类。

#### **（5）适用场景与局限**

FIFO 调度算法具有实现简单、调度开销小、执行顺序明确等优点。由于进程按照进入就绪队列的先后顺序执行，调度器无须比较进程优先级或预测任务运行时间，进程的入队、出队以及下一进程的选择均可在 $O(1)$ 时间内完成。同时，非抢占式调度减少了由时间片耗尽引起的上下文切换，降低了进程切换带来的额外开销。

然而，FIFO 的调度性能在很大程度上取决于进程的到达顺序和运行时间分布。当运行时间较长的进程位于队首时，后续短进程也必须等待其释放 CPU，导致系统的平均等待时间、平均周转时间和平均响应时间增大。还可能使 CPU 与 I/O 设备之间的并行性降低，影响系统整体的资源利用率。

此外，FIFO 缺乏对进程连续占用 CPU 时间的限制，也无法根据进程的优先级和紧迫程度动态调整调度顺序。如果当前进程长时间不释放 CPU，其他就绪进程便无法及时获得执行机会，因而难以满足交互式系统和实时系统对响应时间的要求。

综合来看，FIFO 适用于任务运行时间相对接近、对响应时间要求较低、希望减少调度开销的批处理系统。对于任务运行时间差异较大、交互需求较强或具有明确优先级要求的系统，其调度灵活性和响应能力则较为有限。



### 4\.5\.3 SJF 调度算法



**负责人：** 2412103\-唐健



#### （1）算法原理与功能规格



短作业优先（Shortest Job First，SJF）是一种以进程预计服务时间为调度依据的算法，其核心思想是优先选择预计运行时间最短的就绪进程执行，从而缩短短任务的等待时间，降低系统的平均等待时间和平均周转时间。



本实验采用**非抢占式 SJF 调度策略**。当一个进程获得 CPU 后，即使有预计服务时间更短的进程进入就绪队列，也不会由 SJF 主动抢占当前进程。只有当进程主动让出 CPU、阻塞、退出或发生其他调度事件时，调度器才重新选择下一个进程。



由于操作系统无法提前准确获知进程未来的 CPU 运行时间，本实验采用基于历史运行信息的服务时间估计方法，将进程最近一次 CPU burst 的时钟 tick 数作为下一次 CPU burst 的预计服务时间。具体规则如下：



- 对于首次进入就绪队列的进程，由于缺少历史运行信息，将其预计服务时间初始化为 `MAX_TIME_SLICE`，即 5 ticks。

- 在进程运行期间，通过时钟 tick 回调累计当前 CPU burst 的运行时间。

- 当进程离开 CPU 并再次入队时，使用最近一次观测到的 CPU burst 长度更新预计服务时间。

- 当观测到的 CPU burst 长度为 0 时，将预计服务时间设置为 1 tick。

- 当计数达到 `uint32_t` 类型上限时，采用饱和处理，避免计数溢出。

    

SJF 在每次调度时遍历整个就绪队列，选择预计服务时间最短的进程。当多个进程的预计服务时间相同时，按照 FIFO 原则选择较早进入就绪队列的进程；当就绪队列为空时，返回 `NULL`。



调度函数执行流程：



1. 进入调度函数。

2. 判断就绪队列是否为空：为空则返回 `NULL`；否则继续。

3. 遍历就绪队列，读取各进程的预计服务时间。

4. 选择预计服务时间最短的进程；若存在多个服务时间相同的进程，按 FIFO 规则选择最早入队的进程。

5. 返回选中的进程，由公共调度框架完成进程切换。

    

#### （2）涉及文件、函数与数据结构



**涉及文件：**



|文件路径|主要功能|
|---|---|
|`kern/schedule/sched_sjf.c`|实现 SJF 调度算法及调度类 `sjf_sched_class`。|
|`kern/schedule/sched_burst.c`|实现 CPU burst 统计、服务时间估计以及公共队列管理。|
|`kern/schedule/sched_burst.h`|声明 SJF 和 HRRN 共用的辅助函数。|
|`kern/schedule/sched_fifo.c`|提供非抢占式 FIFO 队列管理接口。|
|`kern/schedule/default_sched.h`|声明 SJF 调度类。|
|`Makefile`|提供 `SCHED=sjf` 调度算法构建选项。|
|`CMakeLists.txt`|将 SJF 及公共辅助模块纳入构建配置。|



**涉及函数：**



|函数名称|功能说明|
|---|---|
|`burst_init`|初始化运行队列及 CPU burst 统计相关数据。|
|`burst_enqueue`|完成进程入队，并维护预计服务时间和入队时刻。|
|`burst_dequeue`|将指定进程从运行队列中移除。|
|`SJF_pick_next`|遍历就绪队列，选择预计服务时间最短的进程。|
|`burst_tick`|统计当前进程实际运行的 CPU tick 数。|
|`burst_service`|获取指定进程的预计服务时间。|





通过 `proc->runs == 0` 判断进程是否首次入队，并初始化对应的服务时间估计值。当 PID 被重新使用时，新进程首次入队也会重新初始化相应状态，避免受到旧进程历史统计信息的影响。



#### （3）实际使用的提示词



本模块与 RR、HRRN 调度算法采用统一的实现提示词，具体内容见第 4\.3\.3 节，此处不再重复列出。



#### （4）核心实现与分析



**① 最短作业选择**



```Plain Text
static struct proc_struct *SJF_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *head = &rq->run_list;

    for (list_entry_t *entry = list_next(head); entry != head;
         entry = list_next(entry)) {
        struct proc_struct *proc = le2proc(entry, run_link);

        if (best == NULL || burst_service(proc) < burst_service(best))
            best = proc;
    }

    return best;
}
```



`SJF_pick_next` 是 SJF 调度算法的核心函数，负责根据各就绪进程的预计服务时间选择下一次获得 CPU 的进程。



首先，将候选进程指针 `best` 初始化为 `NULL`，并获取运行队列的链表头节点。随后从队首开始遍历整个就绪队列，使用 `le2proc` 将链表节点转换为对应的进程控制块。



对于每一个候选进程，通过 `burst_service` 获取其预计服务时间，并与当前最优候选进程的预计服务时间进行比较。如果当前尚不存在最优候选，或者新候选的服务时间更短，则更新 `best`。



这里使用严格小于运算符 `<`，而不是小于等于运算符。当两个进程的预计服务时间相同时，不替换已有候选。因此，先进入就绪队列的进程能够优先获得 CPU，实现相同服务时间下的 FIFO 调度规则。



如果运行队列为空，循环不会执行，函数直接返回 `NULL`，无需额外处理空队列情况。



例如，假设当前就绪队列中存在以下四个进程：



|进程|预计服务时间（tick）|
|---|---|
|P1|8|
|P2|2|
|P3|4|
|P4|5|



其中 P2 的预计服务时间最短，因此被选中。假设所有进程均已就绪、服务时间估计不变且执行期间无其他进程到达，则执行顺序为 P2 → P3 → P4 → P1。



**② 调度类注册与绑定**



```Plain Text
struct sched_class sjf_sched_class = {
    .name = "SJF_scheduler",
    .init = burst_init,
    .enqueue = burst_enqueue,
    .dequeue = burst_dequeue,
    .pick_next = SJF_pick_next,
    .proc_tick = burst_tick,
};
```



SJF 通过定义 `sjf_sched_class` 结构体，将自身的调度策略接入公共调度框架。



由于 SJF 和 HRRN 在队列管理及 CPU burst 统计方面具有相同需求，本实验将这些公共操作封装在 `sched_burst.c` 中，复用 `burst_init`、`burst_enqueue`、`burst_dequeue` 和 `burst_tick` 等接口，仅通过不同的 `pick_next` 函数实现各自的进程选择策略。



其中，`burst_tick` 只负责累计进程实际运行的 CPU tick 数，不会像 RR 的 `RR_proc_tick` 一样在时间片耗尽后主动设置 `need_resched`，从而保证 SJF 调度策略的非抢占特性。



**③ 时间复杂度分析**



|操作|实现方式|时间复杂度|
|---|---|---|
|运行队列初始化|初始化队列及策略私有状态表|与状态表大小有关|
|进程入队|队尾插入并维护统计信息|O\(1\)|
|进程出队|删除指定链表节点|O\(1\)|
|选择下一进程|遍历全部就绪进程|O\(n\)|
|CPU burst 统计|更新运行时间计数|O\(1\)|



其中，$n$ 表示当前运行队列中的就绪进程数量。



相比 RR 调度算法直接选择队首进程的 O\(1\) 开销，SJF 每次选择进程时需要遍历整个运行队列，因此具有更高的进程选择开销，但能够根据预计服务时间优化任务的执行顺序。



#### （5）适用场景与局限



**① 平均等待时间与平均周转时间**



在所有作业同时到达、服务时间已知且采用非抢占式调度的条件下，按照服务时间从短到长执行能够使平均等待时间最小。



SJF 通过让短任务优先完成，避免大量短任务长时间等待少数长任务，提高了任务的整体完成效率。因此，该算法适用于服务时间能够准确预测、任务规模相对稳定的批处理系统。



**② 运行长度预测问题**



SJF 的实际性能取决于预计服务时间的准确程度。然而，操作系统通常无法提前准确获知进程下一阶段需要消耗的 CPU 时间。



本实验使用最近一次 CPU burst 的运行时间作为下一次运行时间的估计值。该方法实现简单，并能够利用进程历史运行信息，但如果进程相邻两次 CPU burst 的运行时间差异较大，则估计结果可能出现较大偏差。



此外，新进程由于缺少历史运行信息，只能采用统一的初始估计值，因此在第一次参与调度时无法准确体现不同任务之间的运行长度差异。



**③ 长任务饥饿问题**



SJF 始终优先选择预计服务时间较短的进程。当系统中持续有短任务进入就绪队列时，预计服务时间较长的任务可能反复被推迟，甚至长时间无法获得 CPU，产生饥饿现象。



同时，由于本实验采用非抢占式 SJF，当一个长任务已经获得 CPU 时，即使有新的短任务到达，也必须等待当前任务主动让出 CPU 或发生其他调度事件。



综上，SJF 在服务时间估计准确的情况下具有较好的平均等待时间表现，但其调度公平性存在一定局限。后续实现的 HRRN 调度算法通过将进程等待时间纳入调度依据，在保留短任务优先特性的同时，进一步缓解长任务饥饿问题。



---



### 4\.5\.4 HRRN 调度算法



**负责人：** 2412103\-唐健



#### （1）算法原理与功能规格



最高响应比优先（Highest Response Ratio Next，HRRN）是一种综合考虑进程等待时间和预计服务时间的调度算法。其核心思想是在每次调度时计算所有就绪进程的响应比，并选择响应比最高的进程执行。



响应比的计算公式为：



$R=\frac{W+S}{S}=1+\frac{W}{S} $



其中：



- $R$：进程响应比；

- $W$：进程本次进入就绪队列后的等待时间；

- $S$：进程的预计服务时间。

    

从公式可以看出：



- 当等待时间相同时，预计服务时间越短，进程的响应比越高。

- 当预计服务时间相同时，等待时间越长，进程的响应比越高。

- 当进程持续等待时，其响应比随等待时间不断增长。

    

因此，HRRN 在一定程度上兼顾了 FCFS 的等待公平性与 SJF 的短作业优先特性。



本实验采用**非抢占式 HRRN 调度策略**。进程获得 CPU 后，不会因为其他进程的响应比发生变化而被 HRRN 主动抢占。只有在下一次调度事件发生时，才重新计算各就绪进程的响应比并选择新的执行进程。



预计服务时间的统计方式与 SJF 保持一致，采用进程最近一次 CPU burst 的运行时间作为估计值，新进程的初始预计服务时间为 5 ticks，并将服务时间的最小值限制为 1 tick，以避免出现除零问题。



等待时间通过当前系统时钟 tick 与进程最近一次进入就绪队列的时刻之差获得：



$W = t_{\text{now}} - t_{\text{ready}} $



当进程重新进入就绪队列时，更新其入队时刻，使等待时间仅反映当前轮次的就绪等待过程。



如果多个进程的响应比相同，则按照 FIFO 原则选择较早入队的进程；如果运行队列为空，则返回 `NULL`。



#### （2）涉及文件、函数与数据结构



**涉及文件：**



|文件路径|主要功能|
|---|---|
|`kern/schedule/sched_hrrn.c`|实现 HRRN 响应比比较、进程选择及调度类定义。|
|`kern/schedule/sched_burst.c`|提供 CPU burst 统计、服务时间估计和入队时刻记录。|
|`kern/schedule/sched_burst.h`|声明公共辅助函数。|
|`kern/schedule/sched_fifo.c`|提供 FIFO 队列管理操作。|
|`kern/schedule/default_sched.h`|声明 HRRN 调度类 `hrrn_sched_class`。|
|`Makefile`|提供 `SCHED=hrrn` 调度算法构建选项。|
|`CMakeLists.txt`|将 HRRN 及公共辅助模块纳入构建配置。|



**涉及函数：**



|函数名称|功能说明|
|---|---|
|`burst_init`|初始化运行队列及公共统计数据。|
|`burst_enqueue`|完成进程入队，记录当前入队时刻及服务时间估计。|
|`burst_dequeue`|将指定进程从运行队列中移除。|
|`HRRN_pick_next`|计算并比较各进程响应比，选择响应比最高的进程。|
|`burst_tick`|累计当前进程的 CPU burst 运行时间。|
|`burst_service`|获取进程的预计服务时间。|
|`burst_ready_since`|获取进程最近一次进入就绪队列的时刻。|



HRRN 复用 SJF 所使用的策略私有状态表，在不修改进程控制块和公共调度接口的基础上，实现进程等待时间统计和预计服务时间管理。



在同一次进程扫描过程中，使用统一的 `now = ticks` 记录当前时刻，保证所有候选进程均基于相同的时间基准计算等待时间。



#### （3）实际使用的提示词



本模块与 RR、SJF 调度算法采用统一的实现提示词，具体内容见第 4\.3\.3 节，此处不再重复列出。



#### （4）核心实现与分析



**① 最高响应比进程选择**



```Plain Text
static struct proc_struct *HRRN_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;

    size_t now = ticks;
    size_t best_wait = 0;
    uint32_t best_service = 1;

    list_entry_t *head = &rq->run_list;

    for (list_entry_t *entry = list_next(head); entry != head;
         entry = list_next(entry)) {
        struct proc_struct *proc = le2proc(entry, run_link);

        size_t wait = now - burst_ready_since(proc);
        uint32_t service = burst_service(proc);

        if (best == NULL ||
            (__uint128_t)wait * best_service >
            (__uint128_t)best_wait * service) {

            best = proc;
            best_wait = wait;
            best_service = service;
        }
    }

    return best;
}
```



`HRRN_pick_next` 是 HRRN 调度算法的核心函数，负责遍历当前就绪队列，计算并比较各候选进程的响应比。



首先，将最优候选进程指针 `best` 初始化为 `NULL`，并使用 `now` 保存当前系统时钟 tick。随后从运行队列头部开始遍历所有就绪进程。



对于每个候选进程，通过以下语句计算其等待时间：



```Plain Text
size_t wait = now - burst_ready_since(proc);
```



再通过 `burst_service` 获取该进程的预计服务时间：



```Plain Text
uint32_t service = burst_service(proc);
```



根据 HRRN 的定义，调度器应选择响应比最大的进程。但是，如果直接采用整数除法计算响应比，可能因为小数部分被截断而造成优先级比较不准确；同时，直接计算等待时间与服务时间之和也可能产生整数溢出。



因此，本实验采用交叉相乘的方法比较响应比。



对于两个候选进程 $P_i$ 和 $P_j$，其响应比分别为：



$R_i=1+\frac{W_i}{S_i} $



$R_j=1+\frac{W_j}{S_j} $



由于服务时间始终大于 0，因此：



$\begin{aligned} R_i>R_j &\iff \frac{W_i}{S_i}>\frac{W_j}{S_j} \\ &\iff W_iS_j>W_jS_i \end{aligned} $



由此可知，只需要比较两个交叉乘积即可判断响应比的大小，无需实际进行除法运算。



对应的核心判断语句为：



```Plain Text
(__uint128_t)wait * best_service >
(__uint128_t)best_wait * service
```



其中，使用 `__uint128_t` 将乘法运算提升至 128 位无符号整数类型，以避免较大的等待时间与服务时间相乘时产生整数溢出。



此外，由于候选替换条件采用严格大于运算符 `>`，当两个进程的响应比相同时，保留原有候选进程，从而实现相同响应比下的 FIFO 调度规则。



**② 响应比计算示例**



假设在某次调度时，运行队列中存在三个进程，其等待时间和预计服务时间如下：



|进程|等待时间 W|预计服务时间 S|响应比 R|
|---|---|---|---|
|P1|10|8|2\.25|
|P2|2|2|2\.00|
|P3|3|1|4\.00|



三个进程的响应比分别为 2\.25、2\.00 和 4\.00，其中 P3 的响应比最高，因此被选中。



虽然 P1 的预计服务时间明显长于 P2，但由于 P1 已经等待了较长时间，其响应比超过了 P2。这体现了 HRRN 将等待时间纳入调度优先级后，对长任务长期等待问题的缓解作用。



**③ 调度类注册与绑定**



```Plain Text
struct sched_class hrrn_sched_class = {
    .name = "HRRN_scheduler",
    .init = burst_init,
    .enqueue = burst_enqueue,
    .dequeue = burst_dequeue,
    .pick_next = HRRN_pick_next,
    .proc_tick = burst_tick,
};
```



通过定义 `hrrn_sched_class`，将 HRRN 调度算法接入实验提供的公共调度框架。



与 SJF 类似，HRRN 复用公共的 CPU burst 统计与队列管理接口，只需要将 `pick_next` 函数绑定为 `HRRN_pick_next`，即可实现与 SJF 不同的进程选择策略。



由于 `burst_tick` 不会因时间片耗尽而主动发起重新调度，因此 HRRN 保持非抢占式调度特性。进程阻塞、退出或主动让出 CPU 后，公共调度框架再次调用 `HRRN_pick_next`，根据最新等待时间重新选择执行进程。



**④ 时间复杂度分析**



|操作|实现方式|时间复杂度|
|---|---|---|
|运行队列初始化|初始化队列及策略私有状态表|与状态表大小有关|
|进程入队|队尾插入并更新入队时刻|O\(1\)|
|进程出队|删除指定链表节点|O\(1\)|
|选择下一进程|遍历就绪队列并比较响应比|O\(n\)|
|CPU burst 统计|更新运行时间计数|O\(1\)|



其中，$n$ 表示当前运行队列中的就绪进程数量。



HRRN 与 SJF 的进程选择操作均需要遍历整个就绪队列，时间复杂度均为 O\(n\)。但 HRRN 还需要计算等待时间及进行交叉乘积比较，因此单个候选进程的比较开销略高于 SJF。



#### （5）适用场景与局限



**① 对短任务的优先性**



根据响应比公式：



$R=1+\frac{W}{S} $



当多个进程具有相同且大于零的等待时间时，预计服务时间越短，响应比越高。因此，HRRN 在一定程度上保留了 SJF 的短任务优先特性，有利于缩短短任务的等待时间和周转时间。



**② 对长任务饥饿问题的缓解**



SJF 仅依据预计服务时间进行调度，长任务的调度优先级不会随着等待时间增加而提高，因此容易出现长任务长期等待的情况。



HRRN 将等待时间作为影响调度优先级的重要因素，对于预计服务时间固定的进程，其响应比会随着等待时间不断增长。即使某个进程的预计服务时间较长，在经过足够长时间的等待后，也可能获得比短任务更高的响应比，从而获得 CPU 执行机会。



从响应比公式可以看出，短任务（例如 $S=2$）的响应比增长速度快于长任务（例如 $S=8$），但长任务的响应比同样会随等待时间持续提高，只是需要等待更久才能达到相同的响应比水平。因此，相较于单纯使用预计服务时间的 SJF，HRRN 能够缓解长任务长期得不到调度的问题，在任务完成效率与等待公平性之间取得一定平衡。



**③ 算法局限性**



HRRN 仍然依赖对预计服务时间的准确估计。当进程历史 CPU burst 长度无法反映下一阶段实际运行时间时，响应比计算结果可能偏离实际情况，影响调度效果。



此外，每次调度都需要重新遍历全部就绪进程并比较响应比。当就绪队列中存在大量进程时，调度开销会随进程数量增加。



由于本实验采用非抢占式 HRRN，一个长任务获得 CPU 后，即使其他进程的响应比已经超过当前进程，也必须等待下一次调度事件才能参与新的进程选择。算法对长任务饥饿问题的缓解作用，也不应等同于绝对的公平性或实时性保证。



综上，HRRN 适用于需要兼顾短任务完成效率与长任务等待公平性的批处理系统。相比 SJF，其调度依据更加全面，但实现和运行开销也有所增加，且无法彻底解决服务时间预测不准确的问题。





### 4\.5\.5 优先级调度算法



**负责人：2412566－曹子衿**



#### （1）算法原理与功能规格



本节仍然使用 `lab6_priority`。例如就绪队列中有三个进程，优先级依次为 2、4、4。Stride 下三个进程都能获得时间片，按权重计算的份额分别为 20%、40%、40%。改用严格优先级调度后，只要两个优先级为 4 的进程一直就绪，调度器就在这两个进程之间轮转。优先级为 2 的进程即使已经排在队首，也要继续等待。



本次实现中数值越大优先级越高。`alloc_proc()` 把优先级初始化为 1，`lab6_set_priority()` 将用户传入的 0 设为 1。测试直接构造 PCB 时可能保留零值，比较时也按 1 处理。



#### （2）涉及文件、函数与数据结构



我在 `kern/schedule/sched_priority.c` 中定义 `priority_sched_class`，沿用 `default_sched.h` 中的声明和 Makefile 的 `SCHED=priority` 入口，在 `CMakeLists.txt` 中登记源文件。RR 的几个函数在 `default_sched.c` 中声明为 `static`，所以通过 `default_sched_class` 的函数指针复用初始化、队尾入队、指定节点出队和时间片更新。新增的选择规则集中在 `priority_pick_next()`。



#### （3）实际使用的提示词



本次沿用第 4\.4\.3 节的环境约定和学号，P2 中的启动命令对应 `qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img`。



```Plain Text
[PROMPT]

新增 kern/schedule/sched_priority.c，数值越大优先级越高，同级采用 RR。时间片耗尽请求重调度；阻塞、退出、主动 yield 也是选取下一进程的时机。

[RELY]

Makefile 已把 SCHED=priority 绑定到 priority_sched_class，default_sched.h 已声明该符号。B 的 RR_* 是 static，通过 default_sched_class 的回调复用初始化、队尾入队、出队和 tick 行为。参考 sched_sjf.c 与 sched_hrrn.c 的封装写法。lab6_set_priority 修改当前进程的 lab6_priority；默认和零输入的有效值均为 1。

[GUARANTEE]

导出 priority_sched_class，名称为 "priority_scheduler"；将新增源文件列入 code/CMakeLists.txt。给出跨级选择、同级轮转的一次可重放调度序列，以及 SCHED=priority 的串口完成标记。

[SPECIFICATION]

从队首扫描，第一个最高优先级进程胜出，仅在遇到严格更高值时替换候选。空链表返回 NULL。运行者用完时间片后在队尾重新参与选择。说明选取 O(n)，入队和出队 O(1)。高优先级任务中途就绪、当前进程改变自身优先级，均在下一次正常调度点体现。

构造 [低、高A、高B] 队列：首次选择高A；按框架出队，模拟时间片耗尽并重新入队，再选应得到高B。检查两者交替以及低优先级的等待。执行 make build-sched_bench SCHED=priority，按 P2 命令启动 QEMU，核对类名、sched_bench pass. 和内存回收标记。
```



#### （4）核心实现与分析



```C
static uint32_t effective_priority(const struct proc_struct *proc)
{
    return proc->lab6_priority == 0 ? 1 : proc->lab6_priority;
}

static struct proc_struct *priority_pick_next(struct run_queue *rq)
{
    struct proc_struct *best = NULL;
    list_entry_t *head = &rq->run_list;

    // O(n); strict comparison preserves queue order among equal priorities.
    for (list_entry_t *entry = list_next(head); entry != head; entry = list_next(entry)) {
        struct proc_struct *proc = le2proc(entry, run_link);
        if (best == NULL || effective_priority(proc) > effective_priority(best))
            best = proc;
    }
    return best;
}
```



从 `run_list` 的第一个节点开始遍历，遇到严格更大的值才修改 `best`。空队列不进入循环，直接返回 `NULL`。这里把 `>` 换成 `>=` 就会选中最后一个同级进程，刚刚用完时间片、排到队尾的进程可能马上又被选中。



以测试中的 `[low:1, highA:3, highB:3]` 为例，第一次遍历到 highA 时更新候选，遍历到 highB 时保留 highA。highA 出队运行 5 ticks 后重新排到队尾，队列变为 `[low, highB, highA]`，第二次选到 highB。low 始终在队首，两个同级进程的相对顺序随每次重新入队发生变化。



进程选择需要遍历整个链表，时间复杂度为 $O(n)$。队尾插入和已知节点的删除均为 $O(1)$。时间片用完时由 `proc_tick` 请求抢占，发生阻塞、退出或主动 `yield` 时也会重新选择。执行中途有更高优先级进程就绪，或当前进程修改了自己的优先级，新的次序在下一次正常调度时生效。



第一次编译队列测试时，编译器在 `test_priority_queue.c` 的 `vprintf` 声明处报告 `unknown type name ‘va_list’`。我在测试文件中补上 `<stdarg.h>` 后重新编译，再按上面的顺序逐轮检查选中者和队列。六轮结果及两个高优先级进程离开后的选择见第 5\.5 节。



#### （5）适用场景与局限



对于偶尔就绪、执行时间短的高优先级任务，这种方式可以让它在下一次调度时先于普通任务执行。如果高优先级任务一直就绪，低优先级进程等待再久也不会改变比较结果，因而存在饥饿的可能。可以给就绪等待时间较长的进程逐步提高有效优先级，获得 CPU 后再恢复原值。本次没有加入老化，实验中的低优先级进程依靠高优先级进程退出才继续运行。



### 4\.5\.6 调度算法的比较方法



我把比较分成两组。第一组让四个子进程分别完成指定工作量，记录它们从就绪到第一次运行、从就绪到退出以及在队列中累计等待的时间。将同一组任务在六种算法下各运行三轮，可以对照调度顺序和完成时间。第二组让三个进程先设置好权重，再同时参加 600 ticks 的竞争，直接从时钟中断统计每个进程获得的 CPU 时间。



分开测试的原因与 `fork` 后的执行顺序有关。子进程要先被调度一次，才能在用户态调用 `lab6_setpriority()`。如果它在第一个时间片内已经执行完毕，设置的权重甚至没有参与下一轮选择。两组运行结果分别见第 5\.5\.5、5\.5\.6 节。

# 五、测试与验证

## 5\.1 基础测试（make grade）

**负责人：** 2412266\-杨滢

使用实验提供的自动评分脚本对调度器的基本功能进行验证。测试内容包括 RR 和 Stride 调度算法的基本功能、不同优先级进程的创建与运行、进程退出后的资源回收，以及内存管理和时钟中断等基础功能。如下图所示，所有测试项均显示 `OK`，最终得分为 **60/60**，表明调度器框架及两种基本调度算法均通过了实验提供的自动化测试。

![image\.png](images/image%202.png)

## 5\.2 **FIFO／FCFS 调度算法测试**

**负责人：** 2412266\-杨滢

### **（1）测试方法**

编写用户态测试程序 `user/fifo_test.c`，通过两个阶段验证 FIFO 调度算法的正确性。

- **第一阶段：非抢占性测试。** 通过 `fork()` 创建三个子进程，每个子进程输出开始标记后，利用 `gettime_msec()` 进行持续 120 ms 的忙等待，期间不主动让出 CPU，最后输出结束标记并退出。通过观察输出顺序判断是否发生抢占。

- **第二阶段：主动让出 CPU 测试。** 再次创建三个子进程，每个子进程输出让出标记后调用 `yield()`，待重新获得 CPU 后输出恢复标记并退出，以验证进程重新入队的顺序。

两个阶段均由父进程调用 `waitpid()` 等待所有子进程退出并检查退出状态。执行以下命令，选择 FIFO 调度器并运行测试程序。

```Plain Text
make clean
make -j4 build-fifo_test SCHED=fifo
qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img
```

### **（2）测试结果及分析**

![image\.png](images/image%204.png)

第一阶段中，三个子进程按照 0、1、2 的顺序依次执行，且每个进程的 `start` 和 `end` 输出均成对连续出现，说明进程在运行期间未被时钟中断抢占，符合 FIFO 的非抢占性。

第二阶段中，三个子进程按照 0、1、2 的顺序依次让出 CPU，随后按照相同顺序恢复执行，说明主动让出 CPU 的进程能够正确加入就绪队列尾部，调度器按照先进先出的顺序选择进程。

最终输出 `fifo_test pass.` 和 `init check memory pass.`，表明 FIFO 调度算法符合预期，进程退出及资源回收正常。

## 5\.3 SJF 调度算法测试

**负责人：** 2412103\-唐健

使用 `user/sched_bench.c` 验证 SJF 调度算法的正确性和短任务优先特性。测试通过 `fork()` 创建四个子进程，工作量分别为 12、2、4、1，对应任务 0、1、2、3。每个子进程先执行一段 CPU 运算，然后调用 `yield()` 让出 CPU，再次获得 CPU 后执行第二段相同工作量的运算并退出。父进程用 `waitpid()` 等待全部子进程，并检查退出状态。



测试命令如下：



```Bash
make -j8 build-sched_bench SCHED=sjf SCHED_STATS=1 DEFS=-DBENCH_SCENARIO=4
timeout 10s qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img
```



运行日志中出现：



```Plain Text
sched class: SJF_scheduler
sched_bench pass.
init check memory pass.
```

![image\.png](images/image%207.png)

说明 SJF 调度类加载成功，四个子进程均正常完成测试，并通过退出状态检查和内存检查。



本次测试中，任务完成顺序为：

**任务 1 → 任务 3 → 任务 2 → 任务 0**

短任务 1 和任务 3 优先完成，中等任务 2 随后完成，工作量最大的任务 0 最后完成，体现了 SJF 对短任务的优先调度特性。由于新进程首次入队时预计服务时间统一为 5 ticks，调度器在第一次调度时无法准确区分各任务长度，因此实际工作量最小的任务 3 并未最先完成。这说明基于历史 CPU burst 的 SJF 与理想情况下服务时间完全已知的 SJF 存在差异。SJF 采用非抢占式策略，长任务一旦获得 CPU，后续到达的短任务必须等待下一次调度事件。

根据日志中的调度统计，各任务数据如下：

平均首次响应时间为：



$\overline{T_r}=\frac{1+21+26+32}{4}=20.00\text{ ticks}$



平均累计就绪等待时间为：



$\overline{T_w}=\frac{23+21+30+32}{4}=26.50\text{ ticks}$

最终，系统输出 `sched_bench pass.` 和 `init check memory pass.`，表明测试程序正常完成，所有子进程成功退出，并通过内存检查。



## 5\.4 HRRN 调度算法测试

**负责人：** 2412103\-唐健

HRRN 测试使用与 SJF 相同的 `user/sched_bench.c` 和四进程负载，工作量仍为 12、2、4、1，每个子进程同样执行两段 CPU 运算并在中间调用 `yield()`。该测试主要观察两点：等待时间相同时短任务是否优先；持续等待的任务是否能通过响应比增长获得调度机会。



响应比计算公式为：



$R=\frac{W+S}{S}=1+\frac{W}{S} $



其中 $W$ 为进程本轮进入就绪队列后的等待时间，$S$ 为基于历史 CPU burst 得到的预计服务时间。



测试命令如下：



```Bash
make -j8 build-sched_bench SCHED=hrrn SCHED_STATS=1 DEFS=-DBENCH_SCENARIO=4
timeout 10s qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img
```



运行日志中出现：



```Plain Text
sched class: HRRN_scheduler
sched_bench pass.
init check memory pass.
```

![image\.png](images/image%2010.png)

说明 HRRN 调度类加载成功，四个子进程均正常完成测试，父进程成功回收全部子进程，并通过退出状态检查和内存检查。

本次测试中，任务完成顺序为：

**任务 1 → 任务 3 → 任务 2 → 任务 0**

短任务 1 和任务 3 优先完成，中等任务 2 随后完成，工作量最大的任务 0 最后完成。本次 HRRN 与 SJF 的任务完成顺序相同，但各任务的首次响应时间和累计就绪等待时间存在差异。

HRRN 同时考虑预计服务时间和等待时间，随着进程等待时间的增加，其响应比也会相应提高。但在本次测试负载下，等待时间的补偿尚未使长任务的响应比超过其他待执行任务，因此整体完成顺序仍体现了短任务优先的特点。

根据日志中的调度统计，各任务数据如下：

平均首次响应时间为：



$\overline{T_r}=\frac{1+19+21+28}{4}=17.25\text{ ticks}$



平均累计就绪等待时间为：



$\overline{T_w}=\frac{27+29+30+32}{4}=29.50\text{ ticks}$

两种算法的对比如下：

从实验结果来看，HRRN 的平均首次响应时间比 SJF 减少了 2\.75 ticks，但平均累计就绪等待时间增加了 3\.00 ticks，总被切入次数也有所增加。在本次测试负载下，SJF 在平均等待时间方面表现更好，而 HRRN 在平均首次响应时间方面表现更好。

虽然 HRRN 在理论上能够通过等待时间补偿缓解长任务饥饿问题，但本次实验中长任务 0 仍然最后完成，其累计等待时间也未减少。因此，HRRN 并不保证在所有负载下均优于 SJF，其实际效果与任务到达顺序、预计服务时间及等待时间密切相关。

由于上述数据均来自单次 QEMU 运行，实验结果主要用于观察两种算法的调度特性，不能作为判断算法整体性能优劣的唯一依据。

从结果看，HRRN 的平均首次响应时间略低于 SJF，但平均累计就绪等待时间高于 SJF。长任务 0 在 HRRN 中先于任务 2 完成，累计等待时间由 18 ticks 降至 16 ticks，体现了 HRRN 对等待任务的补偿作用。HRRN 并不保证所有负载下的平均等待时间都低于 SJF，其主要优势在于缓解单纯短作业优先可能造成的长任务长期等待。





## 5\.5 优先级调度算法与 Stride 调度测试



**负责人：2412566－曹子衿**



### 5\.5\.1 测试环境与命令



本节使用 12 月 24 日在 `92ee81c` 上复测的结果，以 `cc307f5` 作为动态入场修复前的对照。队列测试在容器内直接调用调度类，动态入场测试用 64 位整数计算期望值。`fork`、`waitpid`、`priority.c` 及各组负载均在 RV64 的 QEMU/OpenSBI 环境下运行。



**终端准备。** 此前已保存完整串口和统计结果。重新编译和采集的命令见附录二。



```Bash
cd "$HOME/Documents/OS_Project/lab6/.artifacts/report-gxmlBv/logs"
```



我先对照第 5\.1 节的评分输出和评分时的串口。`make grade` 退出码为 0，得分 60/60。`tools/test_lab6.c` 分别用测试队列调用 RR 和 Stride 的回调，这两项均通过，但这一轮启动时的类名为 `FIFO_scheduler`。要观察 Stride 下的进程份额，还需要单独指定 `SCHED=stride`。



```Bash
grep -E '^(sched class|\[Test)' p3-grade-serial.log
grep 'Total Score' p3-grade.log
grep -E 'compare\(ffff|compare\(00000010|^PASS|^CASE (wrapped|overflow|next PID)' p3-boundaries.log
```



![image\.png](images/image%201.png)



`test_stride_queue.c` 用 24 个 PCB 做了 4096 次队列操作。跨回绕的用例中，PID 101 被选中后，累计值变成 1073741807，即 `0x3fffffef`，重新入队后选到 PID 102，与第 4\.4\.4 节的计算一致。



### 5\.5\.2 新建进程和阻塞进程的入队



**（1）同一组事件下的修复前后对照。** `test_stride_admission.c` 另外为每个进程保存一个 64 位的逻辑值，每次在所有可运行进程中直接找最小值。当有多个最小值时，只检查调度器选到的进程是否属于这一组，避免把斜堆中相等节点的排列顺序写成预期结果。



```Bash
for version in old fixed; do
  echo "$version"
  grep -E 'pid=101 .*expected=2147483647|minimum|^OLD|^PASS|^RESULT' "$version-oracle.log"
  grep '"exit"' "$version-oracle.json"
done
```



![image\.png](images/image.png)



旧版 PID 101 的 `actual=0`，随后 `key[i] == minimum` 检查失败，程序退出码为 1。修复后同一步的 `actual=2147483647`，整个测试输出 `RESULT selections=74 failures=0`，退出码为 0。测试还覆盖了长时间睡眠后唤醒、连续回绕、修改权重、时间片到期和主动让出 CPU。



**（2）在 QEMU 中观察父子进程。** 我在 `user/stride_admission.c` 中让父进程先执行四次 `yield`，再逐轮创建子进程并等待。子进程退出后，父进程从 `waitpid` 返回，检查退出码并回收子进程。测试构建打开 `LAB6_STRIDE_ADMISSION_TRACE`，记录进入队列前后的值。



```Bash
gzip -dc admission-qemu.serial.log.gz |
  grep -E '^(sched class|STRIDE ADMIT pid=[2-5]|ADMISSION |stride_admission pass|init check)'
```



![image\.png](images/image%206.png)



第一轮中，子进程 PID 3 首次就绪，`old=0`，入队时 `key=V=4294967292`。父进程 PID 2 打印 `WAIT` 后进入等待。子进程打印 `done` 并退出，父进程的 `reason=wake` 出现在 `WAIT` 和 `REAP` 之间，原来的 2147483643 更新为 4294967284，与这一次的 `V` 相同。三轮均观察到这个顺序。这样可以把父进程在 `waitpid` 中实际发生的阻塞唤醒与前面四次普通让出 CPU 区分开。



### 5\.5\.3 在 Stride 下运行 priority\.c



`make build-priority SCHED=stride` 中，`priority` 指用户程序，`stride` 指内核选用的调度算法。父进程按创建顺序等待五个子进程，子进程分别把自身权重设为 1～5。每执行一次 `spin_delay()`，计数器 `acc` 加一。程序每累计 4000 次才检查一次系统时间，超过 2000 ms 后输出结果并退出。



```Bash
grep -E '^(sched class|kernel_execve|child pid|main: pid|sched result|init check)' \
  ../work/fixed/code/report/logs/p3-priority-qemu.log
awk -F, 'NR>1 {printf "w=%d  pid=%d  acc=%7d  share=%6.2f%%  target=%6.2f%%\n",$1,$2,$3,100*$7,100*$8}' shares.csv
```



![image\.png](images/image%203.png)



我按父进程 `waitpid` 的顺序把 PID 与权重对应起来，结束时间取各子进程自己打印的值。五个子进程共执行 4196000 次循环，工作量占比取 $acc_i/\sum_j acc_j$。



|权重|PID|acc|结束时间（ms）|工作量占比|权重占比|
|---|---|---|---|---|---|
|1|3|400000|2010|9\.53%|6\.67%|
|2|4|616000|2020|14\.68%|13\.33%|
|3|5|840000|2020|20\.02%|20\.00%|
|4|6|1064000|2020|25\.36%|26\.67%|
|5|7|1276000|2010|30\.41%|33\.33%|



本轮 `sched result` 为 `1 2 2 3 3`。查看 `priority.c` 可以看到，程序以第一个子进程的计数为分母，再对相对倍数取整。例如 PID 7 的计数是 PID 3 的 $1276000/400000=3.19$ 倍，输出为 3。按总量计算，PID 7 占 30\.41%，与目标 33\.33% 相差约 2\.92 个百分点。



各进程完成的工作量随权重增加。它们首次取得 CPU 的时刻不同，设置权重之前已经按初始权重获得过一次调度，结束时又有 4000 次循环的检查间隔。因此这里的 `acc` 只用来估计相同循环下完成的工作量。第 5\.5\.6 节再对照同一时间段内的 CPU tick 数。



### 5\.5\.4 严格优先级与同级轮转



`tools/test_priority_queue.c` 直接调用优先级调度类。在每次选择之后，我按框架的顺序将选中进程出队，连续调用五次 `proc_tick`，检查 `need_resched` 后再把它排到队尾。下半部分取自 `SCHED=priority` 下实际运行的 `sched_bench`，用于核对调度类、负载及退出情况。



```Bash
cat priority-unit.log
gzip -dc benchmark/priority-s1-r1.serial.log.gz |
  grep -E '^(sched class|BENCH scenario|BENCH finish|sched_bench pass|init check)'
```



![image\.png](images/image%209.png)



六轮依次选到 highA、highB、highA、highB、highA、highB。测试将 highA 和 highB 移出队列，模拟阻塞和退出，此时才选到 low。原始优先级为 0 和 1 的进程按同级处理。新到达的高优先级进程和运行中修改的优先级都在下一次选择时生效。串口中的 S1 任务优先级相同，跨级竞争另用第 5\.5\.6 节的负载观察。



### 5\.5\.5 有限工作量下的定量比较



`user/sched_bench.c` 每轮创建四个子进程。我根据 `BENCH job` 中的 PID 对应到退出时打印的 `SCHEDSTAT`，只统计这四个子进程。周转时间取 `finish - arrival`，首次响应时间取 `first - arrival`，累计就绪等待时间取 `wait`。进程入队时开始计时，出队时累加这一段等待时间。父进程在 `waitpid` 中的阻塞时间不计入子进程的等待时间。



每轮吞吐量为 $4/(\max_i finish_i-\min_i arrival_i)$，单位为任务/tick。最后一列为四个子进程的 `switches` 之和，表示它们实际被切入的总次数。前三项时间先在每轮内对四个子进程求均值，再和吞吐量、切入次数一样，分别取三轮的中位数。



|场景|调度算法|周转（tick）|首次响应（tick）|就绪等待（tick）|吞吐量|切入次数|
|---|---|---|---|---|---|---|
|S0 等长|Stride|6\.50|4\.00|4\.00|0\.4000|4|
|S0 等长|严格优先级|6\.50|4\.25|4\.25|0\.4000|4|
|S1 长短混合|Stride|5\.25|2\.50|2\.50|0\.3636|4|
|S1 长短混合|严格优先级|9\.25|5\.75|6\.75|0\.3636|5|
|S2 错峰到达|Stride|7\.75|5\.75|5\.75|0\.3077|4|
|S2 错峰到达|严格优先级|6\.25|4\.00|4\.00|0\.2857|4|
|S3 不同优先级|Stride|6\.50|4\.25|4\.25|0\.4000|4|
|S3 不同优先级|严格优先级|6\.25|3\.75|3\.75|0\.4000|4|
|S4 两段计算|Stride|15\.50|2\.75|10\.00|0\.1739|8|
|S4 两段计算|严格优先级|15\.50|4\.75|10\.25|0\.1905|10|



S0 中四个任务的工作量均为 4。S1 改为 12、2、4、1。以 S1 第一轮的任务 3 为例，它在两次运行中都于第 1 个 tick 就绪。Stride 下它第 1 个 tick 就开始运行，严格优先级下到第 10 个 tick 才开始运行，首次响应时间分别为 0 和 9 ticks。这里四个进程的初始权重相同，斜堆的等值节点和链表队首恰好先后选到了不同长度的任务。Stride 的选择过程并没有读取任务长度。



S2 中父进程在相邻两次 `fork` 之间执行一段计算，使任务错峰到达。S3 中四个任务长度相同，各自在首次执行后设置优先级 1～4。两种策略在 S3 中的切入次数中位数都是 4，单看这组数据很难观察到修改权重的作用。



**六种算法在 S4 下的结果。** 我在同一版本上补测了 FIFO、RR、SJF 和 HRRN。每个任务连续完成两段与 S1 相应任务等长的计算，中间主动 `yield` 一次。本表采用各算法三轮的中位数，第 5\.3、5\.4 节保留各自单轮的观察。



```Bash
tail -1 benchmark.log
column -s, -t < s4/all.csv
gzip -dc s4/sjf-s4-r1.serial.log.gz |
  grep -E '^(sched class|BENCH (yield|resume) job=1|SCHEDSTAT pid=4 |sched_bench pass|init check)'
```



![image\.png](images/image%205.png)



|调度算法|周转（tick）|首次响应（tick）|就绪等待（tick）|吞吐量|切入次数|
|---|---|---|---|---|---|
|FIFO|19\.50|6\.75|14\.50|0\.1905|8|
|RR|16\.50|5\.50|11\.00|0\.1739|10|
|SJF|15\.00|7\.75|9\.75|0\.1905|5|
|HRRN|15\.50|6\.25|10\.25|0\.1905|8|
|Stride|15\.50|2\.75|10\.00|0\.1739|8|
|严格优先级|15\.50|4\.75|10\.25|0\.1905|10|



这组数据中，四个子进程各执行两段计算，SJF 的切入总数却只有 5 次。看第一轮 PID 4 的串口，`BENCH yield job=1` 后紧接着出现 `BENCH resume job=1`，退出时 `switches=1`。任务 1 第一段执行得较短，重新入队后又被选中，`next == current`，因此执行了两次计算，只发生一次切入。RR 下长任务 0 的第一轮记录为 `switches=4`，两段计算中还发生了时间片到期后的切换。



FIFO 下任务 0 先执行了较长的一段计算，后面几个任务都要等它主动让出 CPU。SJF 在这组负载中平均等待时间较短，首次响应却比 RR 慢。Stride 的三轮平均周转时间分别为 15\.50、24\.00、15\.25 ticks。短任务的执行时间有时不足一个 tick，仿真运行时的波动也会影响结果，我主要结合各次调度的顺序解释这些差异。



### 5\.5\.6 持续竞争下的 CPU 份额及低优先级进程的恢复



我用 `user/sched_compete.c` 创建三个一直做计算的子进程，权重分别为 2、4、4。为了让低优先级进程也能先设置好自己的权重，前两个到达的进程在设置后暂时阻塞。第三个进程到达后唤醒前两个进程，同时记录三者的 CPU 和等待时间。这个同步过程只在打开 `LAB6_COMPETE` 的测试构建中使用。



经过 600 ticks，在时钟中断中读出各项增量。对于一直留在就绪队列中的进程，`ready_wait()` 还要加上从最近一次入队到当前时刻的等待，否则一个从未出队的进程反而会显示等待时间为 0。两个高优先级进程完成后，低优先级进程继续运行至共同截止时刻后的第 200 个 tick。



```Bash
for policy in stride priority; do
  gzip -dc "benchmark/$policy-compete-r1.serial.log.gz" |
    grep -E '^(sched class|COMP WINDOW |COMP SAMPLE|COMP RECOVERY|sched_compete pass|init check)'
done
```

![image\.png](images/image%208.png)



三轮中，两种算法各自的 CPU tick 分配均与第一轮一致。下表以 PID 为序，时间单位为 tick。



|调度算法|PID|权重|CPU 时间|就绪等待|CPU 占比|
|---|---|---|---|---|---|
|Stride|3|2|115|485|19\.17%|
|Stride|4|4|245|355|40\.83%|
|Stride|5|4|240|360|40\.00%|
|严格优先级|3|2|0|600|0\.00%|
|严格优先级|4|4|300|300|50\.00%|
|严格优先级|5|4|300|300|50\.00%|



Stride 下 PID 3 获得 $115/600=19.17\%$ 的 CPU 时间，比按权重计算的 120 ticks 少 5 ticks，另两个进程分别获得 245 和 240 ticks。三者的实际份额接近 20%、40%、40%。这里 600 个 tick 的起止时刻对三个进程都相同，消除了第 5\.5\.3 节中各自检查结束时间带来的偏差。



严格优先级下，PID 3 已经就绪，却在整个窗口中等待了 600 ticks。PID 4、5 各运行 300 ticks。第一轮两个高优先级进程退出后，PID 3 输出 `COMP RECOVERY pid=3 chunks=609604`，说明它还能继续运行。本次观察到的是一段有明确起止时间的等待。如果始终存在更高优先级的可运行进程，且优先级不随等待时间改变，PID 3 就可能一直得不到 CPU。

---

# 六、实验总结与收获

## 6\.1 对操作系统的理解

### 6\.1\.1 本实验涉及的重要知识点及其与 OS 原理的联系

**2412266\-杨滢**


| 实验中的知识点 | 对应的 OS 原理 | 含义、联系与差异 |
|---|---|---|
| 调度器框架 `sched_class` | 调度机制与调度策略的分离 | OS 原理中，调度机制负责完成进程调度的基本操作，调度策略决定选择哪个进程运行。实验通过函数指针封装不同调度算法，使其能够复用统一的调度框架，降低了算法与内核之间的耦合。 |
| 运行队列 `run_queue` | 就绪队列管理 | OS 原理中的就绪队列用于组织所有等待 CPU 的就绪进程。实验根据不同调度策略采用链表、斜堆等数据结构管理进程，体现了数据结构对调度效率的影响。 |
| 时钟中断与 `need_resched` | 抢占式调度 | OS 原理中，操作系统通过时钟中断获得 CPU 控制权。实验中，调度器通过 `proc_tick()` 更新调度信息，在满足调度条件时设置 `need_resched` 标志，并在适当的时机调用 `schedule()` 完成调度。 |
| RR 调度算法 | 时间片轮转调度 | RR 算法为每个进程分配一定长度的时间片，时间片耗尽后将其重新加入就绪队列尾部。实验通过维护 `time_slice` 字段实现时间片管理，使多个进程能够轮流使用 CPU。 |
| Stride 调度算法 | 比例份额调度 | Stride 算法通过为不同进程设置不同的步长，使进程按照权重获得相应比例的 CPU 时间。实验通过维护进程的累计步进值并选择最小值对应的进程实现调度，同时需要考虑有限位宽整数的溢出问题。 |
| FIFO／FCFS 调度算法 | 先来先服务调度 | 按照进程进入就绪队列的先后顺序分配 CPU。实验通过队尾插入、队首选取实现先进先出，并取消时间片耗尽引起的抢占，体现了非抢占式调度的特点。 |
| SJF 与 HRRN 调度算法 | 短作业优先与高响应比优先调度 | SJF 优先选择预计运行时间较短的进程，HRRN 则综合考虑等待时间和预计运行时间。实验需要将理论中的运行时间和响应比转化为内核能够维护和计算的调度依据。 |
| 优先级调度算法 | 基于优先级的进程调度 | 根据进程优先级决定 CPU 的分配顺序。实验将优先级纳入进程选择过程，使不同重要程度的进程获得不同的调度机会，同时也需要关注低优先级进程的饥饿问题。 |


通过本次实验，我们进一步理解了不同调度算法在公平性、响应时间、周转时间和调度开销之间的权衡。即使使用相同的进程管理机制，仅改变就绪队列的组织方式和进程选择规则，也会产生不同的运行结果。因此，调度算法的选择需要结合系统目标与实际工作负载。



**2412566－曹子衿**

|实验内容|对应的操作系统原理|本次理解|
|---|---|---|
|`wakeup_proc`、`schedule`|进程状态与就绪队列|正在执行的普通进程仍为 `PROC_RUNNABLE`，它的节点已从运行队列中取出|
|`proc_tick`、`need_resched`、`proc_run`|时钟中断与抢占|时间片用完提出调度请求，选中的进程与当前进程不同才需要切换现场|
|`lab6_stride` 和 `lab6_stride_v`|比例份额调度|比较累计值决定下一次运行机会，虚拟时间决定新进程从哪里开始竞争|
|`sched_wait` 和 `sched_cpu`|就绪等待与处理器利用|进程在就绪队列内等待的时间、睡眠时间和实际占用 CPU 的时间要分别统计|

Lab5 中，我在 `do_fork()` 的最后检查子进程能否正常进入就绪状态。这次沿着同一处 `wakeup_proc()` 往下看，才发现队列为空时，父进程还可能在运行。若只把斜堆里的进程列出来，恰好漏掉了下一轮要和子进程比较的父进程。把它的累计值也写出来，动态入场时选错进程的原因就很清楚了。



### 6\.1\.2 OS 原理中重要但本实验未涉及的知识点

**2412266\-杨滢**

1. **多级反馈队列调度（MLFQ）:**多级反馈队列根据进程的运行行为动态调整其所在队列的优先级和时间片长度，能够兼顾交互型进程的响应速度与计算密集型进程的执行效率。本实验未涉及多级队列之间的动态迁移及优先级调整机制。

2. **多处理器调度与负载均衡：**多处理器系统需要考虑各 CPU 之间的负载分配、进程迁移、处理器亲和性以及缓存局部性等问题。本实验主要围绕单处理器环境下的进程调度展开，未涉及多个 CPU 对运行队列的并发访问与协调。

3. **实时调度算法：**实时操作系统需要保证任务在规定的截止时间内完成，典型算法包括最早截止时间优先（EDF）和速率单调调度（RMS）。本实验主要关注普通进程的 CPU 分配，未涉及任务截止时间约束及实时任务的可调度性分析。

4. **优先级反转与优先级继承: **当高优先级进程等待低优先级进程持有的资源时，可能出现优先级反转现象。操作系统通常通过优先级继承或优先级天花板协议缓解该问题。本实验虽然实现了优先级调度，但未进一步研究进程调度与资源互斥之间的相互影响。



**2412566－曹子衿**

这次测试中，PID 3 得不到 CPU 时一直在就绪队列中。若高优先级进程等待 PID 3 持有的锁，情况就变成了高优先级进程阻塞、低优先级进程需要先获得 CPU 才能释放锁。前一种情况可以考虑按等待时间老化，后一种情况还需要考虑锁的持有关系。本次 `sched_compete` 中三个进程独立计算，没有涉及优先级继承。



**2412103－唐健**

本次实验中，SJF 和 HRRN 均采用最近一次 CPU burst 的运行时间作为下一次服务时间的估计值。当进程相邻两次运行时间差异较大时，这种估计方式可能导致调度顺序不够合理。实际操作系统还可以采用指数平均法，综合历史运行时间与最近一次运行时间，提高预测的稳定性。

此外，本实验采用非抢占式 SJF，未进一步实现最短剩余时间优先调度（SRTF）。如果长任务正在执行时有短任务到达，SRTF 可以根据剩余服务时间决定是否抢占当前进程，从而改善短任务的响应速度，但也会增加进程切换开销和剩余运行时间的维护成本。



## 6\.2 AI 协作开发的经验

**2412266\-杨滢**

**（1）在编写提示词之前，需要先理解已有的代码框架。**

本次实验涉及多个调度算法，各算法均需要遵循统一的 `sched_class` 接口。如果仅向 AI 描述算法原理，生成的代码容易与已有的进程管理机制不兼容。因此，我们首先分析 `schedule()`、`wakeup_proc()` 等函数的调用关系，再通过提示词明确运行队列的维护方式、进程状态以及各个接口的职责，使生成的代码能够正确接入现有框架。

**（2）通过明确的功能规格和边界条件提高代码生成的准确性。**

在编写提示词时，我们使用 `[SPECIFICATION]` 描述功能要求，使用 `[RELY]` 列出可以依赖的数据结构与接口，并明确代码修改范围。对于调度算法，还需要特别说明空队列处理、重复入队、时间片耗尽、主动让出 CPU 以及整数溢出等边界条件。这些约束能够减少 AI 对框架行为的错误推断，提高代码生成的准确性。

**（3）统一模块接口有助于提高多人协作效率。**

本次实验由三名成员分别负责不同的功能模块和调度算法。由于各成员使用 AI 生成代码时可能采用不同的实现方式，因此提前统一调度器接口、数据结构、编译参数和测试方式十分重要。各成员在统一框架下独立完成开发与测试，能够减少代码合并时的冲突，也便于后续对不同调度算法进行横向比较。





**2412566－曹子衿**

我最初在 Prompt 里写了两个要求，进程重新入队要保留累计值，比较两个值时逻辑差要小于 $2^{31}$。单独看这两条都能通过队列测试。后来把父进程连续运行两次、再创建子进程的过程写出来，才发现我没有交代新进程和被唤醒的进程以什么值入队。补充 Prompt 时，我分别给出 `wakeup_proc()` 和 `schedule()` 的调用条件，让同一个例子在修改前后各运行一次。旧版选错进程的那一步，比只看最后的 `pass` 更容易定位问题。

另一次调整是在分析 `priority.c` 时。评分里 RR 和 Stride 都显示 OK，但同一份串口开头却是 `FIFO_scheduler`。后来我把启动类名、用户程序名和每个 PID 的原始计数一起保留。再看 `sched result` 时，可以直接按源码算出每个整数是怎么得到的，也能和共同窗口内的 CPU 时间相互核对。



**2412103－唐健**

在实现 SJF 和 HRRN 调度算法时，我最初只在 Prompt 中描述了进程选择规则，没有明确预计服务时间的来源。但操作系统实际上无法提前获知进程未来的运行时间，因此我进一步补充了基于历史 CPU burst 的估计方法，明确新进程的初始估计、时间统计方式以及相同优先级下的 FIFO 处理规则。这个过程让我认识到，提示词不仅需要描述算法原理，还需要明确算法在实际代码框架中的实现条件。

在测试阶段，我使用相同的四进程负载对 SJF 和 HRRN 进行比较，并记录任务完成顺序、首次响应时间和累计就绪等待时间。相比仅让 AI 判断程序是否通过测试，这种基于实际运行数据的分析能够更直观地反映不同调度策略的特点，也使我认识到 AI 生成的代码及其分析结论仍需要通过实际实验进行验证。




# 附录一　成员 C 的补充提示词

第 4\.4\.3 节和第 4\.5\.5 节分别列出了两种调度器的实现 Prompt。前两份测试 Prompt 沿用第 4\.4\.3 节第二步的共同约定，P1、P2 分别指斜堆操作和调度类接入，P5 指共同负载测试。



## （1）评分、边界与工作量份额



```Plain Text
[PROMPT]
分别验证原版评分、Stride 的队列与回绕边界、权重对用户进程工作量份额的影响。

[RELY]
使用 tools/inject.py、tools/test_lab6.c、tools/grade.sh、user/priority.c 和 P1/P2。默认策略是 fifo。B 的历史评分在链接 stride_sched_class 时中断。priority.c 运行五个权重为 1–5 的子进程，输出 acc、结束时间和取整后的 sched result。

[GUARANTEE]
交付完整原版 grade 输出、可复现的独立边界测试、显式 Stride 的真实 QEMU 日志，以及五个权重的原始计数和份额表。

[SPECIFICATION]
1. 在容器内 lab6/code 运行 make grade，记录退出码、分数及 RR 和 Stride 的实际测试行。失败时区分编译、链接、启动和断言。
2. 独立测试驱动真实调度类，覆盖空堆、单节点、相等键、删除非根、重入、权重 0 与 UINT32_MAX、时间片 1→0。用有效窗口内的跨回绕初值验证所选 PID；构造一次加步长越过 UINT32_MAX 的情况，按 pick→dequeue→enqueue 检查下一次选择。各项列预期和实测值。
3. 用 make build-priority SCHED=stride 及 P2 的 QEMU 命令运行，记录类名、PID、权重、acc、结束时间和 sched result。计算 acc_i / sum(acc)，和权重 i 的目标 i/15 对照。解释相同循环中的 acc 作为 CPU 工作量代理的意义，并讨论起跑时差、短测和整数取整。
```



## （2）共同负载与持续竞争



```Plain Text
[PROMPT]
用团队现有 benchmark 比较 Stride 与严格优先级，再用持续竞争实验观察两种策略的份额与饥饿。输出可供全组并表的原始日志和结果表。

[RELY]
user/sched_bench.c 提供场景 0 等长、1 长短混合、2 错峰到达、3 不同优先级、4 双 burst 加一次 yield。SCHED_STATS=1 输出 arrival、first、finish、cpu、wait、switches。子进程首次运行后才设置权重，这会影响首次响应的解释。

[GUARANTEE]
交付两策略 × 五场景的逐轮数据和汇总，并附一个共同窗口内的持续竞争实验。由策略、场景、轮次、PID 能定位原始输出。

[SPECIFICATION]
使用同一镜像和代码版本。示例命令为 make build-sched_bench SCHED=stride SCHED_STATS=1 DEFS=-DBENCH_SCENARIO=4，另一个策略使用 SCHED=priority。每次启动核对策略、场景、sched_bench pass. 和 init check memory pass.。按全组已有重复规则采样；尚无约定则每种组合做三轮，列逐轮结果与中位数。引用 B 的单轮结果时标明样本数。

用 BENCH job 的 PID 匹配四个测量子进程。周转 = finish-arrival，首次响应 = first-arrival，就绪等待取 wait，吞吐量 = 4/(末个 finish-首个 arrival)，单位为任务/tick。switches 求和标为“测量子进程被切入总数”。按场景解释这些量，阻塞与就绪等待分别处理。

持续竞争实验先让任务就绪并设置好各自权重，再开启共同统计窗口；设计启动次序或同步方式，让低优先级任务能完成准备。让同级竞争跨越多个时间片。记录窗口内 CPU tick 增量或等价的循环进度，并在有限高优先级任务结束后观察低优先级恢复。对 Stride 比较实际份额与权重占比，对严格优先级报告最高等级占用及同级分配。区分窗口内实测的等待和高优先级永久就绪时的理论饥饿条件。
```



## （3）动态入场修复



```Plain Text
[PROMPT]
修复 OS_Project 的 Lab6 Stride 调度器在动态入场时可能选错进程的问题。新进程首次就绪、阻塞进程被唤醒时，将其 stride 对齐当前运行队列的虚拟时间基线；当前进程因时间片耗尽或主动 yield 重新入队时，保留已经累计的 stride。直接修改代码并执行测试，交付可审查的差异、测试结果和原始日志。

[RELY]
团队仓库为 lab6/，代码根目录为 lab6/code/。按根 AGENTS.md 核对实际 Issue、Owner、分支和验收条件。已知合并基线为 cc307f5，开始前核对当前版本。成员 C 学号为 2412566，保留课程标记。课程依据为 docs/lab6/guide.md 的功能模块三与溢出讨论，组内职责见 docs/lab6/Lab6分工说明.md 第三、四节。查阅 ADR 0011、0012、0014，并以本地 A/B 实现为准。

当前 lab6_stride 是 uint32_t，BIG_STRIDE=0x7fffffffU。模差比较要求所有参与排序的逻辑键跨度严格小于 2^31。当前 wakeup_proc() 处理首次就绪和阻塞唤醒，schedule() 单独处理 runnable current 的重新入队。当前运行者通常不在堆中，因此堆为空时仍可能有任务在运行。课程测试还会直接调用 enqueue() 插入预设 stride 的 PCB。

复用已有 Docker + Ubuntu 22.04 + linux/amd64 环境，目标 RV64。原版评分和 QEMU 使用现有项目入口。把新日志写入独立目录，保留此前 P5 的原始串口、CSV 和源码哈希清单。

[GUARANTEE]
修复后，对每个运行队列维护基线 V。按跨回绕的逻辑顺序解释时，所有就绪任务以及当前正在运行、可能重新入队的任务，其键均位于 [V, V + BIG_STRIDE]。据此说明为何比较跨度始终小于 2^31。证明应覆盖初始化、外部入场、选中并增加步长、普通重新入队和队列暂空五种事件。

提供一个能区分修复前后的确定性回归用例。旧版须实际暴露入场键或调度顺序错误，修复版须在相同事件序列下通过。每项验证给出代码版本、策略、负载、命令、退出码、关键输出和日志路径。单元测试与真实 QEMU 结果分别记录，未成功执行的运行验证标为 NOT VERIFIED。

[SPECIFICATION]
1. 在每个 run_queue 中保存 32 位 Stride 基线 V，初始化为 0。stride_pick_next() 选出根节点后，先将该进程增加步长前的 stride 保存为 V，再按现有有效权重与步长规则更新该进程。允许 32 位自然回绕。空队列 pick 返回 NULL 并保留 V，最后一个节点出队时也保留 V。

2. 在框架能确定“首次就绪或阻塞唤醒”的位置增加最小的可选策略钩子。在中断保护区内、实际入堆前，由 Stride 将到达进程的 lab6_stride 设为 V。其他策略未提供该钩子时沿用原路径。普通 enqueue() 保留传入的键，schedule() 重新排入 current 时不调用入场钩子。不要用 stride==0、堆是否为空或 proc->rq==NULL 推断入场原因，这些条件在正常回绕或普通重新排队时也可能成立。

3. 保留现有斜堆、比较器、步长计算和剩余时间片语义。记录公共框架接口变更，供成员 A 审阅。在 ADR 中明确“唤醒时从当前 V 重新竞争，不累积休眠补偿”是本项目的工程选择。本次只修复动态入场，不改变按次选择计费的规则。

4. 在确定性测试中，用独立的宽整数逻辑时间作为参考，不复用待测模差比较器生成期望值。至少覆盖新任务在基线推进后加入、旧任务休眠超过半圈后唤醒、跨 0xffffffff 回绕、堆为空但仍有当前运行者、时间片耗尽及 yield 后累计值保留、修改权重后的下一次步长。检查基线、入场键、所选任务是否属于合法最小值集合、队列计数和归属。并列最小值允许按现有堆规则任选。

5. 在真实 RV64/QEMU 中通过 fork 和实际阻塞/唤醒路径验证两种外部入场，核对启动类为 stride_scheduler、任务完成和 init check memory pass.。证据应能区分“正确对齐 V”和“任务最终能退出”。可使用仅测试构建启用的观测点记录 PID、入场原因、旧键、V 和入场后的键。

6. 运行原版 make grade、既有 Stride 边界测试、严格优先级队列测试，并在独立输出目录回归两策略五场景 benchmark 和共同窗口竞争实验。每种策略、场景沿用三轮规则。按首次运行顺序和份额可能受新入场规则影响来解释数据，不要求修复后的指标逐项等于旧版。按 prompts/README.md 归档实际发送的 Prompt，最后列出改动文件、修复前后证据、验证结果及剩余限制。
```



---



# 附录二　成员 C 的复测命令


第 5\.5 节的截图命令读取本轮保存的输出。重新采集时，在 Mac 上启动 Docker Desktop，依次执行下面两段命令。项目使用已有的 `os-project-lab:ubuntu22.04-amd64` 镜像，旧版对照需要 `lab6` 仓库中的 `cc307f5`。运行前可用 `git -C lab6 rev-parse --short HEAD` 核对本轮版本 `92ee81c`。两段命令共用同一个终端中的 `run` 变量。



## （1）原版评分、进程入队和两种策略的测试



第一段在 `lab6/.artifacts` 下新建独立目录。`verify_stride_admission.py` 分别构建旧版和当前版本，运行原版 `make grade`、队列测试、进程入队测试、30 轮有限负载和 6 轮持续竞争。旧版对照应出现 `old-oracle exit=1`，修复版为 `fixed-oracle exit=0`。随后在修复版副本中执行 `make build-priority SCHED=stride` 并计算工作量占比。



```Bash
cd "$HOME/Documents/OS_Project"
mkdir -p lab6/.artifacts
run=$(mktemp -d lab6/.artifacts/report-XXXXXX)
echo "$run"
docker compose --env-file env/versions.env -f env/compose.yaml run \
  --rm -T --pull never lab python3 -B - "$run" <<'PY'
import subprocess, sys
from pathlib import Path
sys.path.insert(0, 'lab6/code/tools')
import verify_stride_admission as test
base = Path(sys.argv[1]).resolve()
test.OUT, test.COPY = base / 'logs', base / 'work'
test.main()
code = test.COPY / 'fixed/code'
subprocess.run(['python3', 'tools/verify_stride.py', 'priority'], cwd=code, check=True)
log = code / 'report/logs/p3-priority-qemu.log'
with (test.OUT / 'shares.csv').open('w') as out:
    subprocess.run(['python3','tools/priority_shares.py',log], cwd=code, stdout=out, check=True)
PY
```



## （2）补测 S4 并汇总六种算法


第一段运行成功后，沿用同一份构建副本和 `BENCH_SCENARIO=4`，补测其余四种调度算法。下面的命令按 `BENCH job` 记录的 PID 筛选四个子进程，汇总三轮中位数。`s4/all.csv` 中的 `switches` 为四个子进程被切入的总次数。



```Bash
docker compose --env-file env/versions.env -f env/compose.yaml run \
  --rm -T --pull never lab python3 -B - "$run" <<'PY'
from pathlib import Path
import sys, gzip, re, csv, statistics
base = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(base / 'work/fixed/code/tools'))
sys.argv = [sys.argv[0], str(base / 'logs/s4')]
import compare_schedulers as b
assert not any(b.OUT.iterdir())
for policy in ('fifo', 'rr', 'sjf', 'hrrn'):
    b.command(policy, ['make','-j8','build-sched_bench','SCHED='+policy,
                       'SCHED_STATS=1','DEFS=-DBENCH_SCENARIO=4'])
    for i in range(1, 4):
        b.boot(f'{policy}-s4-r{i}', ['sched class: '+policy.upper()+'_scheduler',
               'BENCH scenario=4','sched_bench pass.','init check memory pass.'])
with (b.OUT / 'all.csv').open('w') as f:
    table = csv.writer(f)
    table.writerow(['policy','rounds','turnaround','response','wait','throughput','switches'])
    for policy in ('fifo','rr','sjf','hrrn','stride','priority'):
        root = base/'logs/benchmark' if policy in ('stride','priority') else b.OUT
        runs = []
        for i in range(1, 4):
            with gzip.open(root/f'{policy}-s4-r{i}.serial.log.gz','rt') as stream:
                s = stream.read()
            pids = set(re.findall(r'BENCH job=\d+ pid=(\d+)',s))
            rows = [list(map(int,re.findall(r'\d+',line))) for line in s.splitlines()
                    if line.startswith('SCHEDSTAT pid=') and line.split()[1][4:] in pids]
            assert len(pids) == len(rows) == 4
            pid, a, first, end, cpu, wait, count = zip(*rows)
            runs.append([(sum(end)-sum(a))/4, (sum(first)-sum(a))/4, sum(wait)/4,
                         4/(max(end)-min(a)), sum(count)])
        table.writerow([policy,3]+[round(statistics.median(col),4) for col in zip(*runs)])
print((b.OUT / 'all.csv').read_text())
PY
```



两段命令均成功后，执行下面的命令进入新日志目录，再从图 5\-3 的命令开始逐段查看。仿真中的 tick 和循环次数可能随轮次变化，同一组截图和数据表应取自同一轮采集。



```Bash
cd "$run/logs"
```



本次两段复测命令的退出码均为 0。编译时仍有 `user/testbss.c` 数组越界警告和链接器对 `proc.o` 的 `access beyond end of merged section` 提示。内核完成链接，运行时检查通过。第 5\.5 节的结果来自 `lab6/.artifacts/report-gxmlBv/`。其中 `logs/` 保存评分、单元测试、压缩串口和 CSV，`work/fixed/code/report/logs/` 保存 `priority.c` 的原始输出。`work/old/code/build/` 和 `work/fixed/code/` 中的 `build/`、`obj/`、`bin/` 为可重建的编译产物。

