# Lab6 进程调度实验提示词汇总


## 01 更新进程控制块初始化函数 alloc_proc()


```text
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

<a id='prompt-02'></a>

## 02 更新时钟中断处理


```text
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

<a id='prompt-03'></a>

## 03 RR、SJF 与 HRRN 调度算法


```text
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

<a id='common'></a>

## 成员 C 的共同约定


```text
我负责 OS_Project 的 Lab6 成员 C。团队仓库是 lab6/，代码根目录是 lab6/code/，后续 kern/、libs/、user/、tools/ 均相对代码根目录。每次处理我发出的这一项。实施类 Prompt 直接修改对应文件。

按根 AGENTS.md 核对实际 Issue、Owner、任务分支和本项验收。课程依据取 docs/lab6/guide.md，组内职责取 docs/lab6/Lab6分工说明.md 第三、四节，A/B 实现以本地 lab6 代码为准。复用项目已有 Docker + Ubuntu 22.04 + linux/amd64 环境，目标是 RV64。进入环境可从项目根执行 bash scripts/bootstrap.sh shell，再进入 /workspaces/os-project/lab6/code。

每步给出改动文件、验证命令、退出码、关键输出与日志路径，注明代码版本、策略和负载；尚未完成的运行验证写 NOT VERIFIED。保留课程标记，提交前将本人负责区域的 YOUR CODE 换为本人确认的学号。按 prompts/README.md 将实际发送的重要 Prompt 归档到 prompts/experiments/lab06/。
```

原文中的 P1 指第 04 份的斜堆操作，P2 指第 05 份的调度类接入，P5 指第 09 份的共同负载测试。

<a id='prompt-04'></a>

## 04 Stride 调度算法的比较函数与斜堆操作


```text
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

<a id='prompt-05'></a>

## 05 Stride 的进程选择、时钟节拍与调度类接入


适用[成员 C 的共同约定](#common)。

```text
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

<a id='prompt-06'></a>

## 06 FIFO／FCFS 调度算法


```text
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

<a id='prompt-07'></a>

## 07 严格优先级调度与同级轮转



P2 中的启动命令为 `qemu-system-riscv64 -machine virt -nographic -bios default -kernel bin/ucore.img`。

```text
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

<a id='prompt-08'></a>

## 08 Stride 评分、回绕边界与工作量份额测试



```text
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

<a id='prompt-09'></a>

## 09 共同负载与持续竞争测试



```text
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

<a id='prompt-10'></a>

## 10 Stride 新建进程与阻塞唤醒进程的入队修复



```text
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
