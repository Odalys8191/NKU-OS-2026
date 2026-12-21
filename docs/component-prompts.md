# Lab7 同步互斥 · 组件 Prompt

在 OS_Project 根目录开始。先发送一次「共同上下文」，再依次复制 P0–P12 的文本块。换会话时，补发共同上下文和上一项的关键输出。P0 用于复核已准备的工作目录，已有核对结果时可从 P1 开始。

| 顺序 | 任务 | 推理强度建议 | 选择理由与本步验收 |
| --- | --- | --- | --- |
| P0 | 核对框架、版本和缺口 | medium | 逐文件核对，找齐 17 处迁移标记与 2 处新功能标记 |
| P1 | 物理页分配与页表映射 | high | 对照页表、引用计数和分配器自检，验证重映射 |
| P2 | 异常进出、上下文和内核线程 | high | 对齐 RV64 汇编与 C 结构，核实两种返回路径 |
| P3 | 地址空间、进程生命周期与系统调用 | high | 追踪资源所有权、失败清理和同步测试的启动路径 |
| P4 | 调度与定时唤醒 | high | 协调就绪队列、等待状态与每次时钟中断的唯一计时入口 |
| P5 | 模块三 · 同步基础理解题 | medium | 沿一条真实调用链回答五问 |
| P6 | 模块一 · 条件变量 | high | 检查等待者、通知者与新进入者之间的执行权交接 |
| P7 | 模块二 · 管程版哲学家 | high | 验证环形相邻关系、阻塞路径与两侧重新判定 |
| P8 | 主线评分与正常运行 | high | 区分注入测试、常规内核输出和超时退出 |
| P9 | Challenge 1 · 死锁与重入探测 | xhigh | 确定资源归属和等待环，排除正常竞争的误报 |
| P10 | Challenge 2 · 简化 RCU | xhigh | 推演并发读写、宽限期和旧对象生存期 |
| P11 | 综合回归 | high | 分离测试配置，复核两项扩展对主线的影响 |
| P12 | 实验报告与提交前检查 | medium | 从实测、真实 Prompt 和代码位置整理报告 |

推理强度按每项需要同时考虑的状态和分支推荐。可沿用当前编程模型。若没有 `xhigh`，用 `high`，把反例推演和测试结果复核分两轮进行。模型与推理强度为 `Not specified by course materials`。

## 使用前核对

- **本地起点**　团队仓库在 `lab7/`，本地分支 `lab7` 从 [lab6 的 f8943ae](https://github.com/Odalys8191/NKU-OS-2026/commit/f8943ae8ea1e1dd21264caa3aaf97d863a8b39e3) 创建。`lab7/code/` 是[课程发布的 Lab7 框架](http://oslab.mobisys.top/lab2026/labcode.html)，没有迁入实现。当前 Git 差异包含框架替换，回看单步改动时应与该步开始前的文件比较。前序代码可用 `git -C lab7 show f8943ae:code/kern/process/proc.c` 这类命令读取。
- **复核原件**　`.artifacts/lab7/lab7.zip` 中的 `lab7_new/` 对应 `lab7/code/`。本次下载的 SHA-256 为 `be1664d1cd25d03d092682b4cb4517bf7ca543c96c992af6342c343e1de9ef42`。如需比较某文件，可在项目根执行 `unzip -p .artifacts/lab7/lab7.zip lab7_new/kern/sync/monitor.c | diff -u - lab7/code/kern/sync/monitor.c`。`diff` 返回 1 表示内容有差异。
- **A · 课程要求**　[本地指导书](../../docs/lab7/guide.md) 第 19–49 行对应迁移与两个编程模块，第 51–74 行是理解题，第 76–80 行是两项扩展，第 485–495 行是报告与提交要求。包内 `lab5.md` 属于实验五，实验七题意看本地指导书。
- **B · 课堂建议**　按[课堂讲解](../../docs/vibe-coding-guide.md)第 15–23 行与[实验六示例](../../docs/lab6/member-c-prompts.md)编排。每个组件说明依赖、交付接口和可验证的行为。先理解底层阻塞与唤醒，再实现管程。
- **C · 项目约定**　见 [ADR 0001](../../docs/decisions/0001-standard-docker-environment.md)、[ADR 0002](../../docs/decisions/0002-ai-model-policy.md) 和 [协作协议](../../docs/agent-protocol.md)。本次只准备本地分支、原始框架和 Prompt，已获准跳过 Issue。正式实施时按当时的授权和真实任务记录接续。下文的组件切分、扩展设计建议、验证方法与文件命名由项目选用。

## 共同上下文

```text
我在 OS_Project 完成 Lab7 同步互斥。先读根 AGENTS.md、docs/lab7/guide.md 对应段落和本项相关的 ADR，查看 git -C lab7 status --short --branch。核对实际任务、负责人、工作分支和验收点。本轮只执行我发送的组件，编程任务直接修改对应文件。以 lab7/code/ 为代码根，kern/、libs/、user/、tools/ 和 Makefile 都相对它。lab6/ 仅作参考。

使用现有 Docker 环境。从项目根运行 bash scripts/bootstrap.sh shell，容器内进入 /workspaces/os-project/lab7/code，使用项目的 RV64 工具链。每项先保留涉及文件的起始差异，完成后给出改动、命令、退出码、关键输出和仍待验证的内容。日志存放在项目根 .artifacts/lab7/ 下按组件区分。区分静态检查、目标文件编译、内核链接、真实 QEMU/OpenSBI 运行和课程评分。已有失败写 FAIL，未取得运行证据写 NOT VERIFIED。

保持课程测试和标记完整。本人负责的 YOUR CODE 使用我确认的学号替换，尚未提供时保留标记并列入 P12。按 prompts/README.md 归档实际使用的重要 Prompt 和修正，路径为项目根 prompts/experiments/lab07/。实验报告引用实际执行记录。提交、推送和对外协作按我另行给出的授权进行。
```

## P0 · 核对基线与迁移清单｜medium

```text
[PROMPT]
只读核对本机 Lab7 的起点，给我一份按后续 P1–P7 分组的迁移清单。确认代码根、课程框架、工具链和测试入口，指出会影响实现顺序的差异。

[RELY]
读指导书第 19–80、215–223、237–248 行，Makefile、tools/function.mk、tools/inject.py、tools/grade.sh、tools/test_lab7.[ch]。前序参考取团队提交 f8943ae，当前实现以 lab7/code/ 工作树为准。

[GUARANTEE]
输出分支、HEAD、工作树状态、框架版本和一张「位置 / 现有实现 / 待补职责 / 对应步骤 / 最早可验证时机」表。用 bash scripts/bootstrap.sh doctor 核对工具环境，记录命令结果。已准备的本地分支可直接使用。

[SPECIFICATION]
在项目根运行 git -C lab7 rev-parse HEAD、git -C lab7 status --short --branch 和 rg -n '填写|请补充|YOUR CODE' lab7/code/kern。原包共 19 处，其中 17 处属于 Lab2–6，最后两处位于 monitor.c 与 check_sync.c。若已经做过部分组件，结合函数定义检查进度，保留注释的区域也可能已完成。

确认 pmm.c、proc.c、trap.c 各自跨哪些实验。对照 Lab6 特有的 COW、Stride 准入回调与 Lab7 的 mm_sem、run_timer_list、do_sleep。检查 check_sync 在哪里定义、谁会调用、评分脚本往哪里插入测试。说明为什么前期可以单编对象，而完整评分要等五个同步函数和启动路径都齐备。
```

## P1 · 物理内存与映射｜high

```text
[PROMPT]
在 kern/mm/default_pmm.c 和 kern/mm/pmm.c 的 Lab2、Lab4 标记处迁移物理页管理与页映射能力，让 pmm_init 能完成原有自检。为 P3 留出 Lab5 的地址空间复制部分。

[RELY]
读 default_pmm.h、pmm.h、memlayout.h、mmu.h、kern/driver/dtb.h 以及 pmm.c 中现有的 get_pte、page_remove_pte 和三个 check 函数。对照 f8943ae 的同名文件，按 Lab7 的宏、地址布局和测试契约适配。

[GUARANTEE]
提供 free_area、default_pmm_manager 和首次适应分配所需回调，补齐 page_init、page_insert、page_remove。运行 make obj/kern/mm/default_pmm.o obj/kern/mm/pmm.o。列出对象编译结果和留到 P8 核验的启动自检。

[SPECIFICATION]
从 DTB 给出的可用内存推导物理范围，保留内核和页描述符占用的空间。核对 nbase、npage、pages 和 va_pa_offset 的含义，确保分配范围按整页对齐。分配器按地址维护空闲块，整块分配、拆分、双侧合并和分配失败后，空闲页总数应与链表一致。保持 basic_check 和 default_check 原样。

测试同一虚拟地址上重复映射同页、替换为另一页、同页映射两个地址以及删除不存在的映射。核对引用计数、权限、分配失败回滚和 TLB 失效。特别核对本版 check_pgdir 对中间页表项的断言与现有 get_pte 的行为。给出一次引用计数变化的推演，启动时再用 check_alloc_page、check_pgdir 和 check_boot_pgdir 验证。
```

## P2 · 异常入口、上下文与内核线程｜high

```text
[PROMPT]
衔接 kern/trap/trapentry.S、kern/trap/trap.c、kern/process/switch.S 和 proc.c 中的异常入口、线程上下文和 PCB 初始化。让现有 trap、forkrets、kernel_thread_entry 能接上迁入的代码。P3 负责完整进程生命周期，P4 负责调度器。

[RELY]
对照 trap.h 的 trapframe、proc.h 的 context 与 proc_struct、kern/process/entry.S、libs/riscv.h、kern/driver/clock.h 和 kern/schedule/sched.h。参考 f8943ae 对应汇编和 C 文件。读指导书第 237–248 行。

[GUARANTEE]
补齐 RESTORE_ALL、__alltraps 到 trap 的调用、switch_to、interrupt_handler、exception_handler 和 alloc_proc、proc_run、cpu_idle、kernel_thread、copy_thread 等线程基础功能。运行 make obj/kern/trap/trapentry.o obj/kern/trap/trap.o obj/kern/process/switch.o obj/kern/process/proc.o。对后续才定义的外部符号分清声明、定义和链接阶段。

[SPECIFICATION]
按 SAVE_ALL 的 36 个寄存器槽核对返回现场，分别说明从 U 态、S 态进入时 sp 和 sscratch 的含义。切换线程需保存 context 中的 ra、sp 和 s0–s11。新线程首次运行能经 forkret、forkrets 和 __trapret 到达 kernel_thread_entry，参数与入口寄存器符合 entry.S，函数返回后交由 do_exit 处理。

创建 PCB 时让等待原因、亲属关系、队列归属、链表节点、时间片与 Stride 字段具有一致的初始值。核对用户 ecall 和内核发起 exec 的异常路径，保证系统调用从正确的下一条指令继续，返回值约定与 P3 一致。异常分派只引用本框架能提供的接口。

时钟中断要重设下一事件、维护 ticks 并让 run_timer_list 每次执行一次。该函数已在 sched.c 内调用 sched_class_proc_tick。运行 riscv64-unknown-elf-objdump -dr obj/kern/trap/trapentry.o obj/kern/process/switch.o，把寄存器偏移和调用关系作为本项证据。
```

## P3 · 地址空间、进程和系统调用｜high

```text
[PROMPT]
补齐 kern/mm/pmm.c、vmm.c、kern/process/proc.c 和 kern/syscall/syscall.c 中的进程生命周期与系统调用路径。使 init 线程具备启动同步实验、创建子线程、等待它们退出和回收资源的能力。把 Lab7 的 check_sync 接入可调度的线程上下文。

[RELY]
先看 proc.h、vmm.h、libs/unistd.h、user/libs/syscall.c、kern/init/init.c 和 kern/sync/check_sync.c。对照 f8943ae 的普通 fork 路径及项目 ADR 0007–0009。Lab7 的 mm_create 已初始化 mm_sem，proc.c 已有 do_sleep、lab6_set_priority、进程关系与页目录辅助函数。syscall.c 已提供部分处理器和分发表。

[GUARANTEE]
交付 copy_range、dup_mmap、copy_mm、do_fork、do_exit、do_wait、do_kill、do_yield、do_execve 与所需装载逻辑，补齐 proc_init、init_main、syscall、表中缺失的 sys_* 处理器及 sys_pgdir 使用的 print_pgdir。运行 make obj/kern/mm/pmm.o obj/kern/mm/vmm.o obj/kern/process/proc.o obj/kern/syscall/syscall.o。用代码位置说明 kern_init 如何最终到达 check_sync。

[SPECIFICATION]
区分内核线程、CLONE_VM 和普通 fork。普通复制要保留 VMA 范围、访问权限、空洞与数据隔离，使用当前框架支持的独立页复制。检查源 mm 锁、子页目录与部分复制失败时的资源归属。逐项核对多段 VMA 共用页表的回收，父进程在子进程创建失败后仍可继续。

新进程的栈、地址空间和寄存器现场完整后才对进程表和调度器可见。父进程取得子 PID，子进程返回 0。检查先退出后等待、先等待后退出、等待指定 PID 和睡眠期间被 kill 的情形，确保唤醒与回收各发生一次。

核对调用号 a0、参数 a1–a5 和返回值 a0，匹配 P2 的异常入口。保留 SYS_sleep、SYS_gettime、SYS_lab6_set_priority，表中未注册的编号要有明确结果。按当前 ABI 适配 exec 的内核入口与用户态返回。

普通启动和 DEBUG_GRADE 启动均要从可阻塞的 init 线程调用一次 check_sync()。原框架只给出定义，评分器依靠进入此函数运行测试。复用其中的子线程创建、do_wait 与 monitor_free。保留显式选择用户程序的能力，供 sleep 和 sleepkill 分开验证。列出尚需 P4、P6、P7 提供的符号或行为。
```

## P4 · 调度与定时唤醒｜high

```text
[PROMPT]
在 kern/schedule/sched.c、default_sched.c、default_sched_stride.c 回填调度逻辑，复核 proc.c 的 Lab6 字段初始化和 trap.c 的时钟路径。让睡眠、信号量等待和正常时间片调度共用当前框架。

[RELY]
读 sched.h 与 sched.c，沿 do_sleep、add_timer、run_timer_list、wakeup_proc、schedule 和 del_timer 跟踪状态。对照 f8943ae 的 RR、Stride 和 libs/skew_heap.h。现有 sched_init 绑定 default_sched_class，sched_class 只有 init、enqueue、dequeue、pick_next、proc_tick 五个回调。Lab6 的 admit 与 lab6_stride_v 在本版结构中缺席。

[GUARANTEE]
交付 schedule、默认 RR 和适配当前接口的 Stride 实现，保留框架的默认调度类绑定。运行 make obj/kern/schedule/sched.o obj/kern/schedule/default_sched.o obj/kern/schedule/default_sched_stride.o obj/kern/trap/trap.o obj/kern/process/proc.o。说明两个调度类各自的符号和实际启用的策略。

[SPECIFICATION]
检查当前线程仍可运行、已经阻塞、即将退出及就绪队列为空四种情形。普通就绪线程只在队列中出现一次，取出后 rq、链表或斜堆节点与 proc_num 一致。空队列由 idleproc 接手。时间片用尽应请求重新调度，RR 轮转与 Stride 选取均符合各自策略。解释 Stride 在回绕、权重为零和睡眠后重新入队时的处理及局限。

用一次时钟中断说明下一次时钟事件、ticks、run_timer_list 和 proc_tick 的关系。sched_class_proc_tick 是 sched.c 的内部函数，已在 run_timer_list 末尾调用。核对 do_sleep(0)、两个定时器同刻到期、提前唤醒和 WT_KSEM 等待。确认阻塞线程只因相应事件返回就绪态，栈上定时器在 do_sleep 返回前已脱链。

单编通过后尝试 make，记录第一处真实失败及未解析符号。把属于 P6/P7 的缺口列给下一步，修复本阶段造成的编译或链接错误。保留课堂原版评分入口。
```

## P5 · 从线程阻塞到再次获得 CPU｜medium

```text
[PROMPT]
完成指导书第 51–74 行的功能模块三理解题。用 sem 初值为 0、线程 A 调用 down、随后线程 B 调用 up 的具体例子解释阻塞与唤醒。只读分析，在回复中给出可用于报告的文字和时序表。

[RELY]
读 kern/sync/sem.[ch]、wait.[ch]、sync.h、kern/process/proc.h、kern/schedule/sched.c 与实际调度类。以 wait.h 的完整形参为准，标出指导书简写省略的 wait_state、queue、wakeup_flags 和 del 等参数。

[GUARANTEE]
逐项回答 semaphore_t 管什么、wait_queue_t 管什么、down 为什么阻塞、up 怎样唤醒、已唤醒的线程为什么仍需调度。覆盖 sem_init、down、up、try_down、wait_queue_init、wait_current_set、wakeup_wait、wakeup_first。每一段给出可回查的函数名和当前源码行号。

[SPECIFICATION]
时序表按初始化、A 入队、A 让出 CPU、B 释放、A 重新就绪、A 恢复执行六个时刻填写。列出当前执行者、sem.value、等待队列、A 的 state 和 wait_state、唤醒标志与就绪队列归属。解释局部关中断保护的区间，以及 A 栈上的 wait_t 在切换后为何仍有效。

依据 __down 和 __up 的实际分支解释等待人数在哪里体现，核对 B 唤醒 A 时 value 是否增加。指出本实现直接调用的唤醒函数和 wakeup_first 的关系，解释 wait_current_del 如何避免重复删除。再用初值为 1、队列空时 up、资源不足时 try_down 三个对照检查结论。结尾说明条件变量还需要额外解决哪一个执行权交接问题。
```

## P6 · 管程交接与条件变量｜high

```text
[PROMPT]
在 kern/sync/monitor.c 的 lab7 function1 标记处实现条件变量。使线程能够在管程内等待条件，收到通知后持有管程执行权继续运行。用一个通知者和两个等待者解释每次交接。

[RELY]
读指导书第 24–35、389–423 行，kern/sync/monitor.h 的交接约定、monitor_init、sem.c 及 tools/test_lab7.c 中的 test_cv_waiter、test_cv_handoff 和 test_lab7_condvar。沿用 cv->owner、cv->sem、cv->count 与所属管程的 mutex、next、next_count。框架通过 monitor_init 支持多个条件变量。

[GUARANTEE]
交付 void cond_wait(condvar_t *cv) 与 void cond_signal(condvar_t *cv)。保持 monitor_init、monitor_free、结构定义和信号量接口。执行 make obj/kern/sync/monitor.o，用 riscv64-unknown-elf-nm obj/kern/sync/monitor.o 核对两个定义。给出以下三个场景的预期状态，P8 再用真实评分结果核验。

[SPECIFICATION]
调用者进入两个函数时持有管程。等待者登记后释放执行权，优先让已经等待交还的通知者继续，否则允许新线程进入。等待通过信号量阻塞。cond_wait 返回时，当前线程已经取得执行权，等待计数反映仍在等待的线程。

空通知时，count、next_count、三个信号量的值及等待队列保持原状，之后到达的线程仍须等待。存在等待者时，一次通知只让一个等待者先执行。通知者在等待者退出管程或再次等待后才能继续，外部线程在交接途中不能抢入。

核对两名等待者的场景。两次有效通知分别返回后，已恢复人数依次为 1、2，剩余等待数为 1、0，next_count 均回到 0。再推演一名等待者从 cv[0] 醒来立即等待 cv[1] 的情形，第一次通知返回时 cv[1].count 为 1、mutex.value 为 0。解释何时 next_count 为 1，以及为何醒来后再次竞争入口锁可能阻塞整个管程。
```

## P7 · 管程版哲学家就餐｜high

```text
[PROMPT]
在 kern/sync/check_sync.c 的 lab7 function2 区域实现基于管程的哲学家就餐。将条件判定、取叉和放叉作为一个完整组件，使五个线程在竞争下安全完成各自的四轮进餐。

[RELY]
读指导书第 37–49、425–483 行、P6 的交接约定、check_sync.c 中的 state_condvar、mt、mtp、LEFT、RIGHT、N、TIMES 以及 tools/test_lab7.h 的 test_lab7_phi_fn_t。指导书形参写作 i32_t，本包 libs/defs.h 和测试回调使用 int32_t。原有信号量版本可作行为对照。

[GUARANTEE]
实现 static void phi_test_condvar(int32_t i)、static void phi_take_forks_condvar(int32_t i)、static void phi_put_forks_condvar(int32_t i)。保留全局 mt、state_condvar、philosopher_using_condvar 和 check_sync 的名称、可见性和既有测试流程。运行 make obj/kern/sync/check_sync.o 和 make，核对 bin/kernel、bin/ucore.img。

[SPECIFICATION]
phi_test_condvar 由已在管程内的调用者使用。只有 i 处于 HUNGRY 且两侧均未进餐，才可将其置为 EATING 并通知对应条件变量。状态对被通知者要立即可见。若自己直接满足条件，即使没有等待者也能开始进餐。

取叉和放叉负责进入与离开管程。取叉时登记 HUNGRY，无法就餐则在自己的条件变量上阻塞，让其他线程继续。取叉返回时本人已获准进餐。放叉后本人为 THINKING，左右邻居各有一次重新判定的机会。每次交接返回都以当时的共享状态为准。离开管程遵循 P6 的 next 优先规则，思考、进餐与 do_sleep 留在管程外。

用 0 号举例验证环的两端。4 号或 1 号进餐都能挡住 0 号，此时 0 号保持 HUNGRY，mt.cv[0].count 应为 1。阻挡者放叉后 0 号可以继续。若 0 号放叉时 4、1 都饥饿且 3、2 均空闲，4、1 应能同时进入 EATING。再核对 THINKING 的人不会被错误提升。说明安全性依赖的状态不变量，以及有限轮次测试能支持的进展结论。
```

## P8 · 主线评分与正常启动｜high

```text
[PROMPT]
在现有项目容器内验证 P1–P7，分别获得原版评分和普通启动两组证据。若某一项失败，定位到第一个不满足的接口或状态，修复对应实现并重跑受影响的检查。保留首次失败和复测结果，供报告使用。

[RELY]
看 Makefile 的 grade、qemu 目标，tools/inject.py、tools/grade.sh、tools/test_lab7.c、kern/sync/check_sync.c 和 init_main。评分会在 /tmp/lab7_grade 中注入测试，脚本需要干净的 kern/test 路径。普通启动与评分共用 check_sync，评分还会额外启动一次管程版压力测试。

[GUARANTEE]
从 lab7/code/ 运行 make grade，保存完整控制台输出与退出码。之后单独运行 make clean、make、timeout 60s make qemu。按实际情况记录每步退出码、OpenSBI 启动、内核自检、两条评分结果、总分和普通运行的逐人计数。用 Bash 的 PIPESTATUS[0] 或直接重定向保留被测命令的状态。

[SPECIFICATION]
评分成功需要命令退出 0，且确实产生 [Test 1] Condition Variable: PASS、[Test 2] Philosopher Monitor: PASS 和 Total Score: 100/100。每项 50 分。评分脚本内部对 QEMU 使用 40 秒超时并忽略其进程退出状态，故另看实际输出。成功后临时目录会被清理，失败时在下一次运行前检查仍保留的 .qemu.out。

普通启动检查内存自检、调度类和两组线程。分别统计 philosopher_sema 与 philosopher_condvar 的 0–4 号线程，核对每人的 Iter 1–4 各有一次 is eating、各有一次 quit，每组共 20 次进餐和 5 次退出。相邻互斥还要对照 test_phi_blocked_by、test_phi_adjacent_eating 和观察线程。单看输出顺序不能证明互斥。

区分用户态退出、内核空闲、正常进入调试监控器、内核 panic 和卡在等待队列。若 timeout 返回 124，注明最后事件、已完成的断言及仍未验证的退出行为。只有一项评分成功时保留实际分数，按启动路径、计时、交接计数或邻居状态分别定位。
```

## P9 · Challenge 1 死锁与重入探测｜xhigh

课程边界见[指导书第 76–77 行](../../docs/lab7/guide.md#L76)。以下采用有明确持有者的排他资源来验证等待环，用独立的临界区进入记录检查互斥。具体表示和测试开关属于工程建议。

```text
[PROMPT]
实现简化的死锁和重入探测，在实际内核线程竞争中报告风险条件、同线程重入以及不同线程同时进入同一排他临界区的情况。触发异常时打印诊断并进入内核监控器。把可复现实验做成按需启用的独立用例，默认启动保持 P8 行为。

[RELY]
读指导书第 76–77 行、kern/sync/sem.c、wait.c、sync.h、kern/process/proc.h、kern/debug/kmonitor.[ch] 和 P3 的 init_main。资源探测可在 kern/sync/ 中增加具有明确所有权的同步封装与临界区检查接口。check_sync 仍由原评分脚本注入，新增用例放在独立文件中。

[GUARANTEE]
交付探测实现、实际接入点、独立测试入口和可复制的构建运行命令。给出资源标识、线程标识、持有和等待关系的更新规则及清理时机。分别保存正常竞争、环路、递归获取和双线程同时进入四组 QEMU 日志，说明每项判据与可能漏报的范围。

[SPECIFICATION]
以某个排他资源的一次获取为例，说明持有者、阻塞申请者和释放后的新持有者如何变化。区分「持有并等待」等必要条件与已形成的循环等待。报告环路时打印可复核的线程与资源链，并说明在何种资源模型下可以断定死锁。检测点要能在最后一个参与者永久睡眠之前给出结果。正常释放、取消等待或线程退出后移除失效记录，避免 PID 复用导致误报。

区分互斥资源与单向通知。条件变量的 sem、管程的 next 以及普通计数信号量允许其他线程发通知，不能从一次 down 推断它们全部具有排他所有者。短暂保护检测元数据，避免检测逻辑递归进入自身。异常发生时保留一致的诊断快照，在适合调试交互的现场调用 kmonitor，验证诊断之后出现内核监控器欢迎信息或 K> 提示符。

安排 A 持 X、B 持 Y，再让 A 等 Y、B 等 X，使用就绪通知固定先后关系。另测同一线程重复请求不可重入资源，以及两个线程在测试模式中越过同一排他区的进入检查。最后一种用例要直接观察临界区占用记录，即使底层锁遗漏也能报错。正常对照包括单向等待后释放、按相同顺序取得两把锁、管程正常交接。会进入监控器的用例分别启动，记录触发前最后一条事件和预期诊断。
```

## P10 · Challenge 2 简化 RCU｜xhigh

[指导书第 79–80 行](../../docs/lab7/guide.md#L79)要求设计说明和测试用例。可参考 [Linux 内核文档的 RCU 概述与核心接口](https://docs.kernel.org/RCU/whatisRCU.html)。下面建议用单核、串行更新者和分代读者演示发布与延迟回收，具体接口由实现决定。

```text
[PROMPT]
在 kern/sync/ 中实现简化 RCU，选择一个可验证版本号和内容的一致性对象作为内核示例。让读者可以继续使用进入时取得的旧版本，更新者能够发布完整的新版本，并在安全时机回收旧对象。提供独立测试与可直接纳入报告的设计说明。

[RELY]
读指导书第 79–80 行、kern/sync/sync.h、sem.[ch]、kern/mm/kmalloc.[ch]、kern/process/proc.h、kern/schedule/sched.c 和现有构建规则。可参考 Linux RCU 的发布、读取和宽限期语义。先说明本内核的 CPU 数、抢占与调度条件，写清本方案对嵌套读取、主动让出 CPU、并发更新者的处理范围。

[GUARANTEE]
交付配对的读侧进入与退出、获取当前指针、发布新版本、等待宽限期和回收旧对象的接口或等价实现。给出内核线程测试、默认关闭的测试入口、构建与运行命令、事件顺序和断言结果。说明测试如何判断旧对象只释放一次。

[SPECIFICATION]
示例对象含版本和可校验的关联字段。更新者在私有副本准备完整后发布，读者在一次读侧区间内使用同一个快照。读者登记与取得指针之间、发布与开始等待之间都可能发生切换，请解释保护方式和可见性。读者使用对象期间允许更新者发布。只在维护必要元数据时短暂保护，等待宽限期时旧读者仍能运行并退出。

建议用分代或等价机制区分更新前的读者与新读者。旧版本在最后一名旧读者退出前保持有效，之后应能完成回收。考虑没有读者、连续更新、分配失败和最后一名读者恰好退出的情形。说明如何避免丢失唤醒、重复回收和跨读侧区间使用旧指针。

构造确定的交错。读者 A 持有 v1，写者 B 发布 v2，读者 C 取得 v2。此时核查 A 的 v1 内容仍完整且回收计数为 0。A 退出后验证 v1 恰好回收一次，C 可继续使用 v2。用独立事件协调发布与回收，让 A 在确认发布后就能退出读侧区间。若读侧约定不允许阻塞，使用符合约定的测试切换点，并说明实际覆盖范围。

再做无读者更新和多轮读写，检查版本一致性、剩余读者、分配与释放记录。框架的 slob_allocated() 固定返回 0，用测试对象的版本、事件与真实释放点作为证据。列出相对 Linux RCU 的简化假设、代价及未验证情形。
```

## P11 · 综合回归与证据整理｜high

```text
[PROMPT]
在主线和两项 Challenge 都完成后，按同一代码版本逐项复验。找出扩展可能引入的误报、挂起和资源回收问题，给报告准备可追溯的测试结果。仅修复有复现证据的回归，并重跑受影响用例。

[RELY]
使用 P8 的原始结果、P9 和 P10 实际交付的开关、运行命令及用例，核对 Makefile、tools/grade.sh、tools/inject.py 和 kern/process/proc.c。先运行项目根的 bash scripts/bootstrap.sh doctor 与 bash scripts/bootstrap.sh verify-qemu，分别记录工具链和 OpenSBI 证据。

[GUARANTEE]
输出「配置 / 命令 / 预期 / 实际 / 退出码 / 结论 / 日志位置」表和剩余问题。记录 HEAD、未提交差异、关键源文件版本、Docker 架构和工具版本。每个配置单独构建，命令切换编译宏时先 make clean，证据存放在构建目录之外。

[SPECIFICATION]
1. 关闭扩展并复跑 P8。检查两条评分结果、总分和普通启动两组各 20 次进餐。核对原版 tools 下的评分文件与课程包一致。
2. 如 P3 已保留用户程序选择入口，分别运行 sleep 与 sleepkill，结合 user/sleep.c、user/sleepkill.c 的实际断言说明验证范围。若入口尚未接通，记录缺口，单列已有的内核定时器验证。
3. 单独启用挑战一。正常争用与合法的管程交接应无告警。逐例检查环路、重入、双线程占用的诊断及监控器现场。区分预期驻留和意外卡死。
4. 单独启用挑战二。验证旧读者跨发布仍可读、新读者读到新值、宽限期结束后恰好回收一次，以及连续更新后的读者与对象计数。
5. 恢复默认配置，从干净构建再次执行 make grade，确认实验开关和测试文件未影响评分。若同时启用两个扩展是受支持的配置，再测正常并用情形。

保留冲突证据。例如评分通过而普通内核 panic 时分别判定。把有限轮次内的运行观察、状态不变量的论证和当前测试未覆盖的情况写开。
```

## P12 · 实验报告与提交前检查｜medium

```text
[PROMPT]
用已完成的 Lab7 源码、真实使用的 Prompt、P5 理解题和 P8–P11 的实测记录，在 lab7/code/ 下整理中文 Markdown 实验报告。沿用已有实验七报告，如尚未建立则使用 lab7/code/lab7.md。保留课程包中的 lab5.md。

[RELY]
按 docs/lab7/guide.md 第 19–80、485–495 行逐项核对。参考 prompts/experiments/lab07/ 的真实归档、当前源码差异与 .artifacts/lab7/ 下对应运行记录。区分本次 Prompt 草稿、实际发送的版本和最终实现，外部参考标出来源。

[GUARANTEE]
交付可独立阅读的报告和一份简短的提交前检查结果。核对代码、报告、测试与实际 Prompt 的相对路径，说明仍缺的学号、测试证据、归档或提交步骤。列出 git -C lab7 status --short --branch 的实际结果。本项止于本地检查。

[SPECIFICATION]
从一次线程等待与唤醒讲起，说明前序迁移如何支撑调度、睡眠和信号量，管程如何交接执行权，哲学家如何借此完成进餐。逐项解释核心函数，纳入 P5 的五问和时序表。用一次有效通知与一次 0 号放叉的状态变化展示关键约束。

两项 Challenge 各写设计目标、适用假设、主要接口、测试场景、实测结果和局限。死锁部分用一条真实诊断链解释结论。RCU 部分用版本与回收事件解释宽限期。每个练习说明规格如何形成、实际 Prompt 怎么写、遇到的真实问题及修正后的证据。缺少记录的地方明确列出待补信息。

对应 OS 原理列出重要概念、各自含义、联系与差异，再列本实验未覆盖的重要知识。核对保留的 lab7 注释、两处学号、17 处前序迁移职责和各项测试结果。仅在本人确认后替换本人负责区域的 YOUR CODE。检查构建产物、原始日志与源文件的边界，标清课程最终上传要求和当前实际 Git 状态。
```

## 结果与文件保留

`lab7/code/` 和 `lab7/docs/` 是要保留的实验工作文件，`prompts/experiments/lab07/` 保存实际使用记录。课程包缓存 `.artifacts/lab7/lab7.zip` 可在确认无需回查后单独删除。需要恢复缓存时，从[课程代码页](http://oslab.mobisys.top/lab2026/labcode.html)重新取得 `lab7.zip` 并比对上方摘要。若版本变化，先对照接口和测试差异。

后续构建产生的 `lab7/code/obj/` 和 `lab7/code/bin/` 可在代码根用 `make clean` 清理。该命令也会清理 `.qemu.out` 等文件，实验日志应先另存。复用项目现有环境，无需新装全局依赖。
