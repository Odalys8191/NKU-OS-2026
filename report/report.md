# OS\-lab5

# **实验基本信息**

|项目|内容|
|---|---|
|**实验名称**|Lab 5: 用户程序|
|**小组成员** |2412266\-杨滢、2412103\-唐健、2412566\-曹子衿|
|**完成日期**|2026\-12\-05|

## **小组分工**

### （1）练习分工

|成员|负责的练习/模块|
|---|---|
|2412266\-杨滢|前置代码迁移、功能模块一：用户态系统调用功能、功能模块四：其余系统调用功能、Challenge：COW 设计与实现 |
|2412103\-唐健|功能模块二：创建加载第一个用户进程功能 、Challenge：COW 测试与 Dirty COW 分析、模拟及修复、Challenge：用户程序预加载问题|
|2412566\-曹子衿|功能模块三：复制用户进程功能、GDB系统调用及返回分支任务|

### （2）实验报告撰写分工

|成员|负责的练习/模块|
|---|---|
|2412266\-杨滢|4\.1、4\.2、4\.5、4\.6\.1、4\.6\.2、4\.6\.3、5\.1、5\.4\.2、5\.4\.3、第三、六章|
|2412103\-唐健|4\.3、4\.6\.4、4\.6\.5、4\.7、5\.2、5\.4\.1、5\.4\.4、第六章|
|2412566\-曹子衿|4\.4、4\.8、5\.3、5\.5、第六章|

---

# **一、实验目的**

1. 了解第一个用户进程创建过程

2. 了解系统调用框架的实现机制

3. 了解ucore如何实现系统调用sys\_fork/sys\_exec/sys\_exit/sys\_wait来进行进程管理

---

# **二、实验环境**

## 2\.1你们使用的 AI 工具

|成员|AI 编程工具|底层模型|备注|
|---|---|---|---|
|2412266\-杨滢|OpenAI Codex|GPT\-6 Astra|无|
|2412103\-唐健|OpenAI Codex|GPT6\.1 Sol|无|
|2412566\-曹子衿|OpenAI Codex|GPT6\.1 Sol|无|

**说明：**

- **AI 编程工具**：指具体使用的终端工具、编辑器插件、桌面应用或浏览器界面

- **底层模型**：指该工具使用的大语言模型及版本

## 2\.2 实验环境

---

# 三、实验整体逻辑分析

### 3\.1 本章节的逻辑主线

Lab5 在前面物理内存管理、异常处理和内核线程的基础上，实现用户进程的创建、运行、复制与退出。本章围绕的问题是：**如何让用户程序在独立的地址空间中运行，并通过系统调用使用操作系统提供的服务。**

在 Lab4 中，系统主要运行内核线程，线程可以直接访问内核资源。引入用户进程后，程序运行在 U 态，访问范围由页表权限限制。当用户程序需要输出字符、创建子进程或结束运行时，需要通过系统调用进入内核，由内核完成相应操作，再恢复用户程序的执行现场。

因此，本实验需要同时管理进程的执行现场和内存资源。执行现场包括寄存器、程序计数器、用户栈和内核栈，决定进程从哪里继续执行；内存资源包括 mm、VMA、页表和物理页，决定进程能够访问哪些地址，以及这些地址对应的页面由谁持有。进程创建、复制和退出时，这两部分需要一起更新。

完整的运行过程可以概括为：

```Plain Text
内核初始化
    ↓
建立 idle 和 init，创建用户程序启动线程
    ↓
解析 ELF，建立用户地址空间和用户栈
    ↓
设置初始 trapframe，通过 sret 进入用户态
    ↓
用户程序执行，通过 ecall 请求内核服务
    ↓
内核处理系统调用，完成进程管理等操作
    ↓
恢复现场，返回用户态继续执行
    ↓
进程退出，父进程等待并回收资源
```

在这一过程中，异常处理连接用户程序和内核，进程管理维护运行状态及父子关系，内存管理提供地址空间和页面资源，调度器负责选择接下来运行的进程。各部分通过系统调用、异常返回和资源回收形成完整的用户进程运行流程。

### 3\.2 功能的逐步实现

1. **首先完成前置代码迁移，建立用户进程运行的基础。**
将 Lab2、Lab3、Lab4 中的物理内存管理、页表操作、异常处理、内核线程和调度代码迁移到 Lab5，并扩充异常返回过程，使其支持用户态和内核态。用户进程的创建需要分配内存、建立映射和恢复执行现场，因此需要先准备这些基础功能。

2. **接着实现用户态系统调用，建立用户程序访问内核服务的入口。**
完成用户库参数封装、ECALL 异常识别、系统调用分发和返回值写回，使用户程序能够通过统一接口请求内核服务。后续的 fork、wait、exit 等操作都依赖这条调用路径，因此先明确调用号、参数和返回值的传递方式。

3. **然后实现第一个用户进程的创建与加载，使用户程序能够实际运行。**
通过启动线程调用程序加载接口，解析 ELF、建立用户地址空间和用户栈，并设置初始 trapframe，通过 sret 进入用户态。完成这一步后，系统就具备了实际执行用户程序、验证系统调用的条件。

4. **在用户程序能够运行的基础上，完成进程复制功能。**
实现 do\_fork、copy\_mm、dup\_mmap 和 copy\_range，为子进程建立 PCB、内核栈、地址空间和执行现场，并维护 PID 与父子关系。已有的用户进程提供复制来源，子进程则复用已经建立的调度和异常返回机制继续执行。

5. **随后完善进程退出、等待回收和调度控制，形成完整的生命周期。**
将 do\_exit、do\_yield、do\_kill 与 do\_wait、调度器配合，实现退出状态保存、父进程唤醒、孤儿托管和资源回收。多进程运行不仅需要创建进程，还需要正确结束进程，因此这一阶段重点保证进程退出后，页面、内核栈和 PCB 能够按顺序释放。

6. **最后完成 COW 扩展，并通过测试与调试验证整体实现。**
在已有 fork 流程上，将立即复制用户页改为共享映射，在写缺页时分配副本或恢复权限。COW 依赖完整的进程复制、异常处理和退出回收机制，因此在这些功能建立后进行集成。随后结合课程评分、COW 专项测试和双重 GDB 调试，检查用户程序运行、内存隔离及特权级切换过程。

---

# 四、实验内容与实现

## 4\.1 前置代码迁移

**负责人：** 2412266\-杨滢

|来源|迁移内容|Lab5 中的适配|
|---|---|---|
|Lab2|物理内存初始化、空闲页管理、物理页分配和释放|保留固件、内核和页描述符区域，维护页面引用计数|
|Lab3|时钟中断、异常入口、trapframe 保存与恢复|根据 SPP 区分用户态和内核态返回，使用 sscratch 切换栈；保留持续运行的时钟调度|
|Lab4：页表|get\_pte、page\_insert、page\_remove 及页表回收|维护用户页权限；仅回收空页表，避免破坏其他 VMA 的映射|
|Lab4：进程|内核线程创建、proc\_run、schedule、switch\_to|适配 Lab5 的退出码、等待状态和父子关系字段，衔接用户进程生命周期|
|构建与启动|Makefile、QEMU 启动和调试入口|使用 \-kernel 传递内核入口，自动选择 GDB，并探测指令集扩展支持|

## 4\.2 功能模块一：用户态系统调用功能

**负责人：** 2412266\-杨滢

### **4\.2\.1 模块功能描述**

本模块完成**从用户态到内核服务的调用过程**。用户程序将调用号与参数放入指定寄存器，执行 \`ecall\`；内核保存现场、识别请求并调用对应服务，再将结果写回保存的 \`a0\`。异常返回后，用户程序从 \`ecall\` 的下一条指令继续运行。

实现中，我把这条路径分为**异常识别**、**系统调用分发**和**具体服务封装**三层。异常层判断当前是不是用户系统调用，分发层检查调用号并提取参数，\`sys\_\*\(\)\` 负责转换参数类型并调用 \`do\_\*\(\)\`。这样的结构使各个系统调用复用相同的入口和返回过程。

### **4\.2\.2 需要实现/修改的函数**

主要文件为 code/kern/trap/trap\.c、code/kern/syscall/syscall\.c，用户封装位于code/user/libs/syscall\.c。

```C++
void exception_handler(struct trapframe *tf);
void syscall(void);
static int sys_exit(uint64_t arg[]);
static int sys_fork(uint64_t arg[]);
static int sys_wait(uint64_t arg[]);
static int sys_exec(uint64_t arg[]);
static int sys_yield(uint64_t arg[]);
static int sys_kill(uint64_t arg[]);
static int sys_getpid(uint64_t arg[]);
static int sys_putc(uint64_t arg[]);
static int sys_pgdir(uint64_t arg[]);
void print_pgdir(void);
// 用户库中的内部封装，与内核 syscall 分别链接
static inline int syscall(uint64_t num, uint64_t arg1, uint64_t arg2,
                          uint64_t arg3, uint64_t arg4, uint64_t arg5);
```

其中，exception\_handler 负责识别系统调用异常；syscall 负责提取调用号、分发请求和写回结果；各个 sys\_\* 函数负责转换参数并调用具体的内核服务。用户库中的系统调用封装同步调整，以保证用户侧与内核侧的参数约定一致。

### **4\.2\.3 最终提示词**

```Bash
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

### **4\.2\.4 关键代码实现迭代过程**

#### **（1）使用显式寄存器完成用户态参数传递**

用户程序调用 getpid、yield 等接口后，最终进入用户库内部的 syscall。其关键实现如下：

```C++
register uintptr_t a0 asm("a0") = num;
register uintptr_t a1 asm("a1") = arg1;
register uintptr_t a2 asm("a2") = arg2;
register uintptr_t a3 asm("a3") = arg3;
register uintptr_t a4 asm("a4") = arg4;
register uintptr_t a5 asm("a5") = arg5;

asm volatile("ecall"
             : "+r"(a0)
             : "r"(a1), "r"(a2), "r"(a3), "r"(a4), "r"(a5)
             : "memory");

return (int)a0;
```

寄存器变量将调用号和参数绑定到 a0—a5。执行 ecall 时，内核就可以从保存的现场中按位置提取请求，而不需要依赖用户栈上的参数布局。

a0 使用“\+r”约束，表示它既是输入也是输出。进入内核前，a0 中保存系统调用号；返回用户态后，同一个寄存器保存处理结果。用户库直接读取该输出变量，并转换为接口要求的 int 返回值。

volatile 保证这段具有外部作用的汇编不会被作为无用代码删除。memory 声明则告诉编译器，调用可能影响内存，使编译器在安排前后的内存访问时考虑这一影响。

本实现采用固定五参数接口，没有使用到的位置统一补 0。

#### **（2）识别系统调用异常并更新返回位置**

用户执行 ecall 后，异常入口保存通用寄存器及相关 CSR。trap 将当前现场设置为 current\-\>tf，随后由 exception\_handler 识别异常类型。

```C++
if (tf->cause == CAUSE_USER_ECALL ||
    (tf->cause == CAUSE_BREAKPOINT && trap_in_kernel(tf) &&
     current != NULL && current->mm == NULL &&
     tf->gpr.a0 == SYS_exec)) {
    tf->epc += 4;
    syscall();
    return;
}
```

第一个条件处理用户态 ECALL。第二个条件与用户程序启动过程配合：内核启动线程尚未拥有用户地址空间，通过固定长度的 ebreak 发起 exec 请求。异常类型、特权级、地址空间状态和调用号共同限定了这条启动入口。

进入系统调用处理前，需要执行 epc 加 4。异常现场保存的 PC 指向引发异常的指令，ECALL 的长度为 4 字节。处理完成后，从下一条指令继续执行，才能避免重复发起同一次调用。

这里与 COW 写缺页的处理有所不同：系统调用完成后需要越过 ECALL，而写缺页意味着原来的 store 尚未成功执行。COW 修复映射后保留 epc，使该写指令重新执行。

#### **（3）通过函数指针表完成统一分发**

内核中的分发表使用系统调用号作为下标，将请求对应到具体处理函数：

```C++
static int (*syscalls[])(uint64_t arg[]) = {
    [SYS_exit]   sys_exit,
    [SYS_fork]   sys_fork,
    [SYS_wait]   sys_wait,
    [SYS_exec]   sys_exec,
    [SYS_yield]  sys_yield,
    [SYS_kill]   sys_kill,
    [SYS_getpid] sys_getpid,
    [SYS_putc]   sys_putc,
    [SYS_pgdir]  sys_pgdir,
};
```

所有处理函数统一接收参数数组，分发器不需要分别了解每种调用的参数类型。新增或修改系统调用时，只需维护相应表项及处理函数。

具体分发过程如下：

```C++
struct trapframe *tf = current->tf;
uint64_t num = tf->gpr.a0;

uint64_t args[5] = {
    tf->gpr.a1, tf->gpr.a2, tf->gpr.a3,
    tf->gpr.a4, tf->gpr.a5
};

int ret = -E_INVAL;
if (num < NUM_SYSCALLS && syscalls[num] != NULL)
    ret = syscalls[num](args);

tf->gpr.a0 = (intptr_t)ret;
```

这里先读取调用号和五个参数，再检查调用号是否超出数组范围、对应表项是否为空。系统调用号并不连续，因此范围检查和空表项检查都需要保留。

调用号使用无符号整数保存，负数形式的非法编号会转换为较大的无符号值，同样无法通过范围检查。返回值初始化为 \-E\_INVAL，只有合法请求才执行对应处理函数。

最后，将处理结果写入 tf\-\>gpr\.a0。这里修改的是保存的用户寄存器现场，异常返回恢复寄存器时，用户程序才能看到结果。通过 intptr\_t 转换，负错误码能够按有符号数扩展到 RV64 寄存器宽度。

#### **（4）按照内核接口转换参数**

各个 sys\_\* 函数负责将统一的参数数组转换为实际接口所需的类型。fork、wait 和 exec 的实现如下：

```C++
static int sys_fork(uint64_t arg[])
{
    return do_fork(0, current->tf->gpr.sp, current->tf);
}

static int sys_wait(uint64_t arg[])
{
    return do_wait((int)arg[0], (int *)(uintptr_t)arg[1]);
}

static int sys_exec(uint64_t arg[])
{
    return do_execve((const char *)(uintptr_t)arg[0],
                     (size_t)arg[1],
                     (unsigned char *)(uintptr_t)arg[2],
                     (size_t)arg[3]);
}
```

sys\_fork 传递当前现场中保存的用户栈指针和 trapframe。进程复制需要据此建立子进程的执行现场，因此这里使用的是陷入前的用户 sp，而不是内核处理函数当前使用的栈指针。

sys\_wait 将参数解释为目标 PID 和退出码存储地址。指针先通过 uintptr\_t 转换，以保留地址宽度，再转换为具体指针类型。

sys\_exec 按顺序传递程序名称、名称长度、ELF 映像地址和大小。封装层完成参数转换后，由 do\_execve 检查参数并加载程序。

其他接口的处理关系如下：

通过这种安排，调用约定集中在系统调用模块中，地址检查和资源操作集中在各具体服务中，模块之间的职责比较清晰。

#### **（5）恢复执行现场并返回用户态**

系统调用处理完成后，控制流返回 trap。在回到用户态前，检查当前进程的退出标志和重新调度标志：

```C++
if (!in_kernel) {
    if (current->flags & PF_EXITING)
        do_exit(-E_KILLED);

    if (current->need_resched)
        schedule();
}
```

这段代码使系统调用与进程控制连接起来。kill 设置的退出请求和 yield 设置的调度请求，都可以在返回用户态前得到处理。

随后，RESTORE\_ALL 从 trapframe 恢复通用寄存器、状态寄存器和返回地址。返回用户态时恢复用户 sp，并通过 sscratch 保存下一次陷入需要使用的内核栈入口。最后执行 sret，用户程序继续运行。

#### **（6）实现调整与验证结果**

实现过程中，首先完成异常识别、分发表和各个内核封装，随后检查用户库并修正参数读取与返回值宽度。

初期专项测试验证了非法调用号、参数转发和用户态返回；完整进程功能接入后，再运行课程用户程序进行验证。

---

## 4\.3 功能模块二：创建加载第一个用户进程功能

**负责人：**2412103\-唐健

### 4\.3\.1 模块功能描述

本模块在 Lab4 内核线程管理机制的基础上，引入用户进程的创建、加载、执行与回收机制，使操作系统具备运行用户态程序的能力，建立从内核线程到用户进程的完整执行链路。

模块主要实现以下功能：

- 扩展进程控制块（PCB），维护进程退出状态、等待状态及父子进程关系。

- 创建用户程序启动线程，通过 exec 系统调用进入程序加载流程。

- 解析 ELF 可执行文件，建立用户虚拟地址空间、页表及用户栈，完成程序段加载与 BSS 初始化。

- 构造用户进程的 Trapframe，通过 RISC\-V 异常返回机制进入用户态。

- 实现进程等待、阻塞唤醒、退出状态获取及僵尸进程资源回收。

用户程序执行结束后，通过 `do_exit()` 进入僵尸状态，由父进程调用 `do_wait()` 完成剩余资源回收，实现进程从创建到销毁的完整生命周期。

### 4\.3\.2 需要实现/修改的函数

**主要文件：** `kern/process/proc.c`

**关联文件：** `kern/trap/trap.c`

本模块需要实现或修改的主要函数如下：

```Plain Text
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
```

**功能说明：**

（1）**alloc\_proc\(\)：进程控制块初始化**

在 Lab4 已有 PCB 初始化机制的基础上，增加 Lab5 所需的进程退出码、等待状态以及父子进程关系字段的初始化。

新分配的 PCB 处于 `PROC_UNINIT` 状态，PID 初始化为 −1，`exit_code` 和 `wait_state` 初始化为 0，子进程指针 `cptr` 及兄弟进程指针 `yptr`、`optr` 初始化为 NULL，为后续进程创建和资源回收建立一致的初始状态。

（2）**kernel\_thread\(\)：创建内核线程**

构造内核线程的初始 Trapframe，将入口函数和参数分别保存至 `s0`、`s1` 寄存器，同时保存 `gp`、`tp` 寄存器状态，并设置 `sstatus` 和程序入口地址。

通过 `do_fork()` 创建新线程，使其首次获得 CPU 时能够进入 `kernel_thread_entry()`，最终执行指定的内核函数。

（3）**init\_main\(\)：初始化用户进程启动环境**

通过 `kernel_thread()` 创建执行 `user_main()` 的启动线程，并使用 `do_wait()` 等待和回收子进程。

当所有用户进程退出后，检查子进程链表及系统进程数量，确保系统仅保留 idle 和 init 两个基础进程。

（4）**user\_main\(\)：选择并启动用户程序**

根据 Makefile 中的测试程序配置，使用 `KERNEL_EXECVE` 或 `KERNEL_EXECVE2` 宏获取嵌入内核的用户程序名称、ELF 映像起始地址及大小，并调用 `kernel_execve()` 发起程序执行请求。

该设计使同一内核启动流程能够适配不同的用户测试程序。

（5）**kernel\_execve\(\)：发起 exec 系统调用**

按照本实验的系统调用约定，将系统调用号、程序名称、名称长度、ELF 映像地址及大小分别保存至 `a0`—`a4` 寄存器。

考虑到 RISC\-V S 态 `ecall` 用于 SBI 服务调用，本实现通过固定长度的 `ebreak` 指令进入内核异常处理流程，并在 `exception_handler()` 中增加针对内核启动线程的 exec 分发逻辑。

异常处理程序将 `epc` 增加 4 字节后调用 `syscall()`，实现与已有系统调用分发模块的衔接。

（6）**load\_icode\(\)：建立用户程序映像**

该函数是本模块的核心，负责将 ELF 可执行文件转换为可运行的用户进程映像，主要包括以下步骤：

在程序段加载过程中，分别根据 `p_filesz` 和 `p_memsz` 确定文件数据与内存区域的范围。通过先清零页面、再复制有效文件数据的方式，保证 BSS 区域及页面边缘得到正确初始化。

在执行现场构造过程中，清除 `sstatus` 中的 `SPP` 和 `SIE` 位，设置 `SPIE` 位，并将 `epc` 设置为 ELF 文件入口地址，使异常返回后的处理器进入用户态执行。

（7）**do\_execve\(\)：执行新程序**

负责检查程序名称、ELF 映像地址及长度，并调用 `load_icode()` 建立新的用户程序映像。

本实现采用先建立新地址空间、再切换并释放旧地址空间的方式，使程序加载失败时能够保留原有地址空间。加载成功后更新进程名称及执行现场，同时保持 PID 和父子进程关系不变。

此外，增加内部辅助函数 `exec_read()`，统一处理来自内核地址空间和用户地址空间的 ELF 数据读取，检查用户映射权限，并支持跨页读取。

（8）**do\_wait\(\)：等待与回收子进程**

支持等待指定 PID 的子进程，以及通过 `pid == 0` 等待任意子进程。

根据子进程状态分别进行处理：

通过中断保护保证子进程状态检查与等待状态登记的一致性，避免丢失唤醒。

`do_wait()` 与 `do_exit()` 共同完成进程资源释放：`do_exit()` 负责释放用户地址空间并将进程设置为僵尸状态，`do_wait()` 负责最终回收内核栈与 PCB。

### 4\.3\.3 最终提示词

```Plain Text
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

### 4\.3\.4 实现迭代过程

本模块采用四段式提示词描述任务目标、依赖接口、交付函数及行为规格，借助 Codex 完成源码实现。实现过程中重点处理了用户程序执行入口、地址空间生命周期以及进程等待回收三个关键问题。

**（1）内核启动线程与 exec 系统调用衔接**

RISC\-V 的 S 态 `ecall` 与 SBI 调用机制相关，内核启动线程需要建立能够进入本地 exec 系统调用处理程序的异常入口。

最终在 `kernel_execve()` 中采用固定长度的 `ebreak` 指令发起执行请求：

```Plain Text
asm volatile(".option push\n.option norvc\nebreak\n.option pop"
             : "+r"(a0)
             : "r"(a1), "r"(a2), "r"(a3), "r"(a4)
             : "memory");
```

同时在 `exception_handler()` 中增加对应的异常识别条件：

```Plain Text
if (tf->cause == CAUSE_USER_ECALL ||
    (tf->cause == CAUSE_BREAKPOINT && trap_in_kernel(tf) &&
     current != NULL && current->mm == NULL &&
     tf->gpr.a0 == SYS_exec)) {
    tf->epc += 4;
    syscall();
    return;
}
```

该设计保留了用户态 `ecall` 系统调用路径，并为内核启动线程提供 exec 执行入口。通过限定异常类型、处理器特权级、当前地址空间及系统调用号，使启动请求能够进入已有系统调用分发模块。

**（2）ELF 加载与地址空间切换**

程序加载涉及新旧地址空间的资源管理。如果在新程序加载完成前释放旧地址空间，可能导致后续 ELF 数据读取失效，或者在加载失败时失去原有执行环境。

最终实现采用延迟切换策略，先完成新地址空间的建立、程序段加载和用户栈初始化，再进行地址空间切换。

```Plain Text
struct mm_struct *old_mm = current->mm;

mm_count_inc(mm);
current->mm = mm;
current->pgdir = PADDR(mm->pgdir);

asm volatile("fence.i" ::: "memory");

write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                ((current->pgdir >> RISCV_PGSHIFT) & SATP64_PPN));

flush_tlb();
```

完成新地址空间及执行现场的更新后，根据旧地址空间的引用计数决定是否释放其资源。

```Plain Text
if (old_mm != NULL && mm_count_dec(old_mm) == 0) {
    exit_mmap(old_mm);
    put_pgdir(old_mm);
    mm_destroy(old_mm);
}
```

该策略将资源申请与最终切换分离，使 ELF 解析、内存分配和页面映射失败时能够通过统一的回滚路径释放新申请的资源。

**（3）进程等待与资源回收的一致性**

子进程退出与父进程等待涉及进程状态、调度及资源生命周期之间的协作。

在 `do_wait()` 中使用中断保护完成子进程检查与等待状态登记：

```Plain Text
current->state = PROC_SLEEPING;
current->wait_state = WT_CHILD;
schedule();
```

父进程重新获得 CPU 后继续检查子进程状态，形成完整的等待与唤醒流程。

对于已经进入僵尸状态的子进程，先完成退出码写回，再移除其哈希表节点及亲属关系，最终释放内核栈与 PCB：

```Plain Text
unhash_proc(child);
remove_links(child);
local_intr_restore(intr_flag);

put_kstack(child);
kfree(child);
```

当退出码写回失败时，保留僵尸进程及其管理信息，使父进程能够重新发起等待请求。



本模块涉及的源码修改已提交至 GitHub 仓库的 `lab5` 分支，提交编号为 `ad36d0a`，为后续用户进程复制模块及 COW 功能集成提供实现基础。

**关键改进点：**

- 建立了从内核启动线程到用户态程序的完整代码路径。

- 实现了具有权限检查、跨页读取和资源回滚机制的 ELF 加载流程。

- 采用延迟地址空间切换策略，保证新旧程序映像的资源生命周期一致。

- 通过进程等待状态与中断保护，实现子进程退出、唤醒及资源回收的协作。

用户程序的实际执行、退出及资源回收结果将在第 5\.2 节中结合集成测试进行验证。



---

## **4\.4 功能模块三：复制用户进程功能**

**负责人：**2412566－曹子衿

### **4\.4\.1 模块功能描述**

本模块把父进程的运行现场组织为一个可独立调度的子进程。我负责 copy\_range\(\)、dup\_mmap\(\)、copy\_mm\(\) 和 do\_fork\(\)，按页、VMA、地址空间和进程四个层次完成普通 fork。父进程取得子 PID，子进程从同一条系统调用之后继续执行，返回值为 0。

普通复制阶段，父子用户虚拟地址相同，页表和数据页分别分配；CLONE\_VM 路径则共享同一个 mm\_struct。下面先说明我实现的基础路径，COW 的共享映射与写缺页机制见 4\.6 节。

### **4\.4\.2 需要实现/修改的函数**

```Plain Text
int copy_range(pde_t *to, pde_t *from,
               uintptr_t start, uintptr_t end, bool share);
int dup_mmap(struct mm_struct *to, struct mm_struct *from);
static int copy_mm(uint32_t clone_flags, struct proc_struct *proc);
int do_fork(uint32_t clone_flags, uintptr_t stack, struct trapframe *tf);
```

**（1）按页复制：copy\_range。** 函数遍历页对齐的用户区间，跳过缺失页表和无效叶项。遇到有效的普通用户页时，分配新物理页，复制整页内容，再由 page\_insert\(\) 建立相同虚拟地址的映射。目标保留 U/R/W/X 权限，A/D 位由插入接口处理。page\_insert\(\) 成功后持有一次映射引用，复制层无需额外增加引用。

```Plain Text
struct Page *page = alloc_page();
if (page == NULL) return -E_NO_MEM;
memcpy(page2kva(page), page2kva(pte2page(*src)), PGSIZE);
uint32_t perm = *src & (PTE_U | PTE_R | PTE_W | PTE_X);
int ret = page_insert(to, page, addr, perm);
if (ret != 0) {
    free_page(page);
    return ret;
}
```

这一接口处理普通 4 KiB 用户页。share=true 或源页带有 PTE\_COW 时返回 \-E\_UNIMP，COW 复制由独立接口承担。插入失败时立即释放尚未交付的新页，已经建立的目标映射留给地址空间层统一回收。

**（2）按区域复制：dup\_mmap。** 按父进程的 VMA 链表顺序创建目标节点，复制起止地址和 vm\_flags，交给 insert\_vma\_struct\(\) 维护排序、vm\_mm 和 map\_count，随后调用 copy\_range\(\.\.\., 0\)。先将 VMA 入链，再复制页面，使中途失败时已经复制的前缀仍在 exit\_mmap\(\) 的遍历范围内。

**（3）地址空间选择：copy\_mm。** 三条路径共用同一资源交付规则：执行现场准备完成后，才把有效 mm 和物理页表根放入子 PCB。

|条件|处理方式|成功后的引用|
|---|---|---|

\| 父进程 mm==NULL \| 创建内核线程，使用 boot\_pgdir\_pa \| 子进程无用户 mm \|

\| 用户 mm，设置 CLONE\_VM \| 共享现有 mm 和根页 \| 本次增加一次 mm 引用 \|

\| 用户 mm，普通深复制 \| 新建 mm、根页，持源 mm 锁调用 dup\_mmap\(\) \| 新 mm 引用为 1 \|



普通复制失败时，先释放源 mm 锁，再按 exit\_mmap → put\_pgdir → mm\_destroy 的顺序释放目标数据映射、中间页表、根页和元数据。exit\_mmap\(\) 先解除全部 VMA 的映射，再释放空页表，避免多个 VMA 共用页表页时过早释放。

**（4）进程准备与发布：do\_fork。** 函数依次分配 PCB、内核栈、mm 和 trapframe。copy\_thread\(\) 把子 trapframe 的 a0 设为 0；用户路径保留传入的原始 sp，并继承异常入口已经前移的 epc。父路径返回新 PID，由 syscall 写回父进程的 a0。

准备成功后，在本地关中断区间内再次检查容量，执行 get\_pid → hash\_proc → set\_links → wakeup\_proc。set\_links\(\) 维护父子及兄弟关系，并增加一次进程计数。失败出口撤销本次 mm 引用，引用归零时释放地址空间，再释放栈与 PCB；共享路径保留父进程持有的引用。该发布方式沿用实验的单 hart 条件。

### **4\.4\.3 最终提示词**

本模块分为页范围复制、VMA 复制和进程创建三次实施，实际使用的四段式提示词如下。

**页范围复制：**

```Plain Text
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

**VMA 复制：**

```Plain Text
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

**地址空间与进程创建：**

```Plain Text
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

### **4\.4\.4 实现迭代过程**

初次编写 dup\_mmap\(\) 时使用了 false，编译提示该标识符未定义。检查课程 defs\.h 后发现框架只定义了 bool 类型，于是将假值参数改为 0。对象编译和真实内核专项随后通过。

普通 fork 接通后，forktest 已打印通过标记，但驱动仍报失败。日志显示串口使用 CRLF，而匹配条件按 LF 编写；统一换行后，32 个子进程的创建、退出与父进程等待能够对应。之后补充用户 sp 保留逻辑，并重新验证两端的返回现场。

---

## 4\.5 功能模块四：其余系统调用功能

**负责人： **2412266\-杨滢

### **4\.5\.1 模块功能描述**

本模块实现**进程退出、主动让出 CPU** 和**终止指定进程**三个操作。它们改变的是进程状态及资源归属，需要和调度器、父子进程关系、地址空间引用计数共同工作。

其中，退出过程分成两步：

1. 正在退出的进程先释放用户地址空间、保存退出码并进入僵尸态

2. 2\. 父进程通过 wait 读取结果，再释放其内核栈和 PCB。

通过这种安排，退出进程能够在自己的内核栈上完成最后一次调度，父进程也有机会获取退出状态。

### **4\.5\.2 需要实现/修改的函数**

主要文件为 code/kern/process/proc\.c。

```Java
int do_exit(int error_code);
int do_yield(void);
int do_kill(int pid);
```

关联接口包括 do\_wait、schedule、wakeup\_proc、exit\_mmap，以及地址空间引用计数操作。

### **4\.5\.3 最终提示词**

```Java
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

### 4\.5\.4 关键代码实现迭代过程

#### **（1）先切换页表，再释放用户地址空间**

do\_exit 首先检查当前进程，禁止 idle 和 init 通过普通退出路径结束。随后进入关中断临界区，处理用户地址空间：

```C++
struct mm_struct *mm = current->mm;

if (mm != NULL) {
    write_csr(satp, ((uintptr_t)SATP_MODE_SV39 << 60) |
                    (boot_pgdir_pa >> RISCV_PGSHIFT));
    flush_tlb();

    current->mm = NULL;
    current->pgdir = boot_pgdir_pa;

    assert(mm_count(mm) > 0);
    if (mm_count_dec(mm) == 0) {
        exit_mmap(mm);
        put_pgdir(mm);
        mm_destroy(mm);
    }
}
```

当前用户页表即将被释放，因此首先将 satp 切换到内核页表，并刷新 TLB。后续清理操作就在有效的内核地址空间中执行，避免继续使用已经释放的页表。

current\-\>mm 和 current\-\>pgdir 也需要同步更新，使 PCB 中保存的信息与处理器实际使用的页表一致。

释放地址空间前，先减少 mm\_count。对于 CLONE\_VM，多个进程共享同一个 mm，其中一个进程退出时，其他进程仍可能使用该地址空间。因此，只有计数降到 0 时，才依次执行完整清理：

COW 中的物理页共享则由 Page\.ref 管理。父子进程拥有不同的 mm，但部分页面指向同一物理页。退出时减少相应映射引用，最后一个引用释放后才归还物理页。这样，地址空间共享和物理页共享都能按照各自的生命周期完成回收。

#### **（2）保存退出码并进入僵尸态**

用户资源处理完毕后，将进程标记为退出，并通知等待中的父进程：

```C++
current->exit_code = error_code;
current->state = PROC_ZOMBIE;
current->wait_state = 0;

struct proc_struct *parent = current->parent;
if (parent != NULL && parent->wait_state == WT_CHILD)
    wakeup_proc(parent);
```

exit\_code 保存进程结束的结果，父进程随后通过 wait 读取。PROC\_ZOMBIE 表示进程已经结束执行，但仍保留退出信息和等待回收的管理结构。

这里没有立即释放 PCB，因为父进程还需要找到该进程并读取退出码。设置僵尸态以后，调度器也不会再把它当作正常可运行进程。

当父进程正在以 WT\_CHILD 状态等待时，wakeup\_proc 将其变为可运行状态。父进程重新得到 CPU 后，再次检查子进程状态并完成回收。因此，唤醒表示父进程可以继续检查，并不意味着它会立即获得 CPU。

#### **（3）将子进程托管给 init**

当前进程退出时，其子进程可能仍在运行，也可能已经退出但尚未被回收。为了保留有效的父子关系，需要将它们交给 init。

```C++
while (current->cptr != NULL) {
    struct proc_struct *child = current->cptr;

    current->cptr = child->optr;
    if (current->cptr != NULL)
        current->cptr->yptr = NULL;

    child->parent = initproc;
    child->yptr = NULL;
    child->optr = initproc->cptr;

    if (child->optr != NULL)
        child->optr->yptr = child;

    initproc->cptr = child;

    if (child->state == PROC_ZOMBIE &&
        initproc->wait_state == WT_CHILD)
        wakeup_proc(initproc);
}
```

循环每次取出当前进程子链表的头结点，再将其插入 init 的子链表头部。

从原链表移除节点时，先将 cptr 移到下一个子进程，并清空新头结点的 yptr。插入 init 的链表时，更新 child 的 parent、yptr 和 optr，同时修改原头结点的反向指针。

这些指针需要成对维护。如果只修改 parent，而没有调整兄弟链，后续 wait 遍历子进程或移除节点时就无法得到一致的进程关系。

被托管的子进程如果已经处于僵尸态，还需要在 init 等待子进程时将其唤醒，使这部分退出信息和资源能够及时回收。

#### **（4）调度离开，由 wait 完成最终回收**

do\_exit 的最后一步是切换到其他进程：

```C++
schedule();
local_intr_restore(intr_flag);
panic("do_exit: zombie resumed");
```

当前进程已经进入僵尸态，正常情况下不会再被调度执行。如果它重新从 schedule 返回，末尾的 panic 会指出状态管理或调度过程中的错误。

do\_exit 不能在这里释放自己的内核栈，因为**当前函数和上下文切换仍然使用这块栈**。PCB 中的**退出码也需要保留给父进程**。因此，最终释放由 do\_wait 完成：

```C++
unhash_proc(child);
remove_links(child);
local_intr_restore(intr_flag);

put_kstack(child);
kfree(child);
```

父进程取得退出码后，先移除子进程的哈希记录与亲属关系，再释放内核栈和 PCB。

exit 与 wait 的资源分工如下：

这种分阶段回收方式使退出状态能够传递给父进程，同时保证执行栈在不再被使用后才被释放。

#### **（5）通过重新调度标志实现 yield**

do\_yield 的实现如下：

```C++
int do_yield(void)
{
    current->need_resched = 1;
    return 0;
}
```

函数设置 need\_resched 后返回，trap 在准备返回用户态时检查该标志，并调用 schedule。

yield 不会将当前进程设置为睡眠态，也不释放任何资源。它表示当前进程主动让出执行机会，进程仍然保持可运行状态，以后可以再次获得 CPU。如果没有其他可运行进程，调度器也可能继续选择当前进程。

将调度请求通过标志传递到统一的返回路径，可以让系统调用先完成必要的状态处理，再进行进程切换。

#### **（6）设置 kill 请求并唤醒等待者**

do\_kill 在关中断临界区中查找目标进程，检查后设置退出标志：

```C++
struct proc_struct *proc = find_proc(pid);
int ret = -E_INVAL;

if (proc != NULL && proc != idleproc && proc != initproc &&
    proc->state != PROC_ZOMBIE &&
    !(proc->flags & PF_EXITING)) {
    proc->flags |= PF_EXITING;

    if (proc->wait_state & WT_INTERRUPTED)
        wakeup_proc(proc);

    ret = 0;
}
```

有效目标必须满足进程存在、不是 idle/init、没有进入僵尸态，并且尚未设置退出标志。通过检查后，使用按位或设置 PF\_EXITING，保留其他已有标志。

对于可中断等待中的目标，还需要调用 wakeup\_proc。否则，目标可能一直停留在等待状态，无法执行到检查退出请求的位置。

do\_kill 返回 0 表示退出请求设置成功。目标随后在返回用户态前，或在 do\_wait 的等待循环中检查 PF\_EXITING，再进入 do\_exit。主动退出和被终止进程由此复用相同的清理过程，统一完成用户页释放、父进程唤醒和子进程托管。

#### **（7）实现中的调整与验证**

本模块实现时，首先明确地址空间与执行栈的释放顺序，再完善父子关系和等待者唤醒，最后检查 yield、kill 的标志是否能在异常返回及等待路径中得到处理。

---

## 4\.6 扩展练习 Challenge：Copy on Write

### 4\.6\.1 总体设计与页面状态转换 

**负责人：** 2412266\-杨滢

#### \(1\) 具体设计

普通 fork 在创建子进程时立即分配并复制用户页。如果子进程很快执行 exec，原来复制的数据可能还没使用就被新程序覆盖。因此，我将复制时机推迟到**第一次写入**：**fork 先让父子进程共享页面，同时撤销可写权限，由写缺页触发后续复制。**

实现采用 \`PTE\_COW = 0x100\`，使用页表项的软件保留位记录“原本允许写、当前因共享而只读”的状态。VMA 中仍保留 \`VM\_WRITE\`，表示程序逻辑上有写权限；PTE 暂时清除 \`PTE\_W\`，用于让硬件捕获写操作。真正只读页面不设置 COW 标志，继续保持只读。

|页面状态|PTE\_W|PTE\_COW|写入或 fork 后的变化|
|---|---|---|---|
|私有可写页|1|0|fork 后父子共享，均变为只读 COW|
|多引用 COW 页|0|1|写入方获得新物理页，恢复可写，其他映射保留原页|
|单引用 COW 页|0|1|写入时直接恢复原页的写权限，无需复制|
|真正只读页|0|0|fork 时共享；非法写入结束相应用户进程|
|无有效映射|—|—|不能作为已有 COW 页处理|

#### \(2\) 最终提示词

```PowerShell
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

### **4\.6\.2 COW 写缺页处理 **

**负责人：** 2412266\-杨滢

COW 将原本可写的共享页面暂时设置为只读。当进程执行写操作时，处理器触发写缺页异常，内核根据页面的共享情况决定复制物理页，或者直接恢复原页的写权限。

本部分主要实现在 kern/mm/cow\.c 中，并通过 kern/trap/trap\.c 接入异常处理流程。核心函数如下：

```C++
int cow_resolve(struct mm_struct *mm, uintptr_t addr);

int cow_prepare_write(struct mm_struct *mm,
                      uintptr_t addr, size_t len);

bool copy_to_user(struct mm_struct *mm, void *dst,
                  const void *src, size_t len);
```

#### （1）从写缺页异常进入 COW 处理

父子进程共享页面后，对应 PTE 的可写位被清除。此时执行 store 指令，会产生 CAUSE\_STORE\_PAGE\_FAULT 异常。异常处理函数取出发生访问的虚拟地址，并调用 cow\_resolve：

```C++
if (tf->cause == CAUSE_STORE_PAGE_FAULT &&
    current != NULL &&
    current->mm != NULL &&
    cow_resolve(current->mm, tf->tval) == 0)
    return;
```

tf\-\>tval 保存引发异常的访问地址，current\-\>mm 则提供当前进程的虚拟内存布局和页表。cow\_resolve 返回 0，说明页面映射已经调整完成，可以恢复执行。

这里保留原来的 epc，不跳过发生异常的指令。原因是这次 store 尚未成功完成，修复映射后需要重新执行，才能真正把数据写入页面。这与系统调用完成后将 epc 增加 4 的处理不同。

#### （2）结合 VMA 和 PTE 判断写入是否合法

写缺页不一定由 COW 引起，也可能是进程试图修改代码段或访问非法地址。因此，cow\_resolve 需要同时检查虚拟内存区域的逻辑权限和页表项的实际状态。

首先检查地址是否位于用户空间，并查找所属的 VMA：

```C++
if (mm == NULL || mm->pgdir == NULL ||
    addr < USERBASE || addr >= USERTOP)
    return -E_INVAL;

struct vma_struct *vma = find_vma(mm, addr);

if (vma == NULL || !(vma->vm_flags & VM_WRITE) ||
    ((vma->vm_flags & VM_STACK) &&
     addr < vma->vm_start + PGSIZE))
    return -E_INVAL;
```

VM\_WRITE 表示程序在逻辑上具有写权限。COW 只是在共享期间暂时撤销硬件写权限，并没有改变 VMA 中记录的访问权限。因此，只有位于可写 VMA 中的页面，才可能通过 COW 处理恢复写入。

对于栈区域，还需要排除底部保护页。保护页用于发现越界访问，不能因为写缺页而被开放。

随后，将访问地址向下对齐到页面边界，并检查 PTE：

```C++
addr = ROUNDDOWN(addr, PGSIZE);

pte_t *pte = get_pte(mm->pgdir, addr, 0);

if (pte == NULL ||
    (*pte & (PTE_V | PTE_U | PTE_COW)) !=
    (PTE_V | PTE_U | PTE_COW) ||
    (*pte & PTE_W))
    goto out;
```

合法的 COW 页必须同时满足：映射有效、允许用户访问、设置了 COW 标志，并且当前不可写。

通过这两层检查，可以区分“原本可写、因共享而暂时只读”的页面和真正只读的页面。代码段等只读区域没有 VM\_WRITE 或 COW 标志，写入时不会被转换为可写页。

#### （3）根据引用计数选择复制或恢复权限

通过权限检查后，从 PTE 中取得对应的物理页，并根据引用计数决定处理方式：

```C++
struct Page *old = pte2page(*pte);
assert(page_ref(old) > 0);

uint32_t perm =
    ((*pte & 0x3ff) | PTE_W | PTE_A | PTE_D) & ~PTE_COW;
```

新的权限保留原页表项的其他标志，设置可写、已访问和已修改位，并清除 COW 标志。接下来分两种情况处理。

当引用计数为 1 时，页面已经由当前映射独占，无需再分配副本：

```C++
if (page_ref(old) == 1) {
    *pte = pte_create(page2ppn(old), perm);
    tlb_invalidate(mm->pgdir, addr);
    ret = 0;
}
```

这种情况可能出现在其他共享者已经退出，或其他进程已经完成写时复制之后。虽然当前 PTE 仍保留只读 COW 状态，但物理页已经不再共享，因此直接恢复写权限即可，页面内容和物理地址都保持不变。

当引用计数大于 1 时，说明其他映射仍然使用原页，需要为当前进程创建私有副本：

```C++
else {
    struct Page *new = alloc_page();

    if (new == NULL) {
        ret = -E_NO_MEM;
        goto out;
    }

    memcpy(page2kva(new), page2kva(old), PGSIZE);

    ret = page_insert(mm->pgdir, new, addr, perm);
    if (ret != 0)
        free_page(new);
}
```

首先申请一个物理页，将原页的全部内容复制过去，再通过 page\_insert 替换当前进程的映射。其他进程的 PTE 没有变化，仍然指向原页。

例如，父子进程最初共享内容为 P 的页面。子进程写入时，内核先复制出内容同样为 P 的新页，再将子进程映射到新页。异常返回后，子进程重新执行 store，其修改只会落在自己的页面上，父进程继续看到原来的内容。

#### （4）维护引用计数、TLB 和失败路径

COW 分离不仅要复制数据，还要同步更新页面引用和地址转换缓存。

共享页被替换时，page\_insert 为新页建立映射引用，并移除当前映射对旧页的引用。旧页仍由其他进程使用，因此不会被提前释放。独占页恢复权限时，物理页及映射关系没有变化，引用计数也不需要改变。

修改 PTE 后还要刷新 TLB。如果处理器继续使用缓存中的旧只读映射，重试写指令时仍可能触发异常。独占恢复路径显式调用 tlb\_invalidate，页面替换路径则通过 page\_insert 完成相应更新。

内存不足时，alloc\_page 返回空指针，函数返回 \-E\_NO\_MEM，此时原 PTE 和原页面内容保持不变。如果新页已经分配，但映射建立失败，则释放新页，避免资源泄漏。

页表检查和修改放在关中断临界区中，使本实验单 hart 环境下的引用计数判断与映射更新保持连续。

#### （5）处理内核向用户空间写入的情况

用户进程主动执行 store 会触发写缺页，但内核也可能向用户地址写入数据，例如 do\_wait 将子进程退出码写入父进程提供的地址。

因此，copy\_to\_user 在实际复制数据前，先调用 cow\_prepare\_write：

```C++
bool copy_to_user(struct mm_struct *mm, void *dst,
                  const void *src, size_t len)
{
    if (cow_prepare_write(mm, (uintptr_t)dst, len) != 0)
        return 0;

    memcpy(dst, src, len);
    return 1;
}
```

cow\_prepare\_write 先检查地址范围、长度溢出和逻辑写权限，再逐页检查目标映射：

```C++
if (*pte & PTE_COW) {
    int ret = cow_resolve(mm, pos);
    if (ret != 0)
        return ret;
} else if (!(*pte & PTE_W)) {
    return -E_INVAL;
}
```

目标页为 COW 页时，提前完成页面分离或权限恢复；普通页面则需要已经具备写权限。整个范围检查完成后，copy\_to\_user 才执行数据复制。

这样，用户直接写入和内核代用户写入都遵循相同的隔离规则。即使 wait 的退出码地址位于共享用户栈上，写回结果也只影响当前进程自己的页面。

### **4\.6\.3 fork 共享映射与引用计数维护**

**负责人：** 2412266\-杨滢

COW 对 fork 的改动集中在地址空间复制阶段。子进程仍然拥有独立的 PCB、内核栈、mm、VMA 和页表，但用户数据页在创建时与父进程共享，直到发生写入再进行分离。

核心函数如下：

```C++
int copy_range_cow(pde_t *to, pde_t *from,
                   uintptr_t start, uintptr_t end);

int dup_mmap_cow(struct mm_struct *to,
                 struct mm_struct *from);
```

- copy\_range\_cow 负责指定地址范围内的页面共享

- dup\_mmap\_cow 负责复制 VMA 并组织各范围的映射

- copy\_mm 将这两个接口接入正式 fork 流程。

#### （1）在 copy\_mm 中选择地址空间复制方式

copy\_mm 根据父进程是否具有用户地址空间，以及是否设置 CLONE\_VM，选择不同的处理方式。

私有 fork 建立目标 mm 和根页表后，在持有源 mm 锁的情况下复制地址空间：

```C++
lock_mm(oldmm);

#ifdef LAB5_EAGER_FORK
ret = dup_mmap(mm, oldmm);
#else
ret = dup_mmap_cow(mm, oldmm);
#endif

unlock_mm(oldmm);
```

默认构建调用 dup\_mmap\_cow。LAB5\_EAGER\_FORK 开关保留普通深复制路径，便于对照两种实现。

COW 与 CLONE\_VM 的共享范围不同。CLONE\_VM 直接共享整个地址空间，一个进程修改映射或数据会作用于共同的 mm；COW 则为父子建立独立页表，暂时共享物理页，写入后各自拥有私有副本。

复制成功后，再将新地址空间设置到子进程 PCB 中：

```C++
mm_count_inc(mm);
proc->mm = mm;
proc->pgdir = PADDR(mm->pgdir);
```

这样，子进程被发布并进入可运行状态时，其地址空间已经建立完成。

#### （2）复制 VMA，保留逻辑访问权限

dup\_mmap\_cow 遍历父进程的 VMA 链表，为子进程建立对应的虚拟内存区域：

```C++
struct vma_struct *new =
    vma_create(vma->vm_start, vma->vm_end, vma->vm_flags);

if (new == NULL)
    goto failed;

insert_vma_struct(to, new);

ret = copy_range_cow(to->pgdir, from->pgdir,
                     vma->vm_start, vma->vm_end);

if (ret != 0)
    goto failed;
```

新 VMA 保留原来的起止地址和权限标志。父子进程因此具有相同的虚拟地址布局，但分别管理自己的 VMA 结构。

这里保留 VM\_WRITE 尤其重要。COW 清除的是 PTE 中的硬件可写位，VMA 中仍然记录程序对该区域具有写权限。发生写缺页后，内核才能根据 VMA 判断这是需要进行 COW 分离的合法写入。

每个 VMA 创建完成后，调用 copy\_range\_cow 建立相应范围的页面共享映射，将虚拟区域管理和具体页表操作分开处理。

#### （3）共享物理页并设置父子页表权限

copy\_range\_cow 首先检查源、目标页表和地址范围，确认目标范围中没有已有映射。随后按页遍历源地址空间，对有效用户页建立共享映射。

关键代码如下：

```C++
uint32_t perm = *src & 0x3ff;

if (perm & PTE_W)
    perm = (perm & ~PTE_W) | PTE_COW;

ret = page_insert(to, pte2page(*src), addr, perm);
if (ret != 0)
    goto rollback;

if (*src & PTE_W) {
    *src = (*src & ~PTE_W) | PTE_COW;
    tlb_invalidate(from, addr);
}
```

首先取得源页权限。对于原本可写的页面，清除子映射的 PTE\_W，并设置 PTE\_COW，再通过 page\_insert 将子 PTE 指向父进程正在使用的物理页。

子映射建立成功后，对父 PTE 执行相同的权限调整。父子两侧都必须撤销写权限：如果只限制子进程，父进程仍可以直接修改共享页，从而影响子进程看到的数据。

父 PTE 修改后立即刷新相应 TLB，保证父进程后续写入也会经过缺页处理。

对于已经具有 COW 标志的页面，继续共享并保留该标志。这支持子进程再次 fork 的情况。对于真正只读的页面，保留原权限，不添加 COW 标志，使代码段等区域继续受到写保护。

#### （4）通过引用计数管理共享页面的生命周期

页面共享后，物理页何时能够释放，取决于还有多少映射在使用它。page\_insert 建立子映射时增加物理页引用，页面分离或进程退出时减少相应引用。

以一个最初由父进程独占的可写页为例，其变化如下：

如果原页只剩一个引用，但 PTE 仍保留 COW 标志，下一次写入会进入 cow\_resolve。此时直接恢复原页写权限即可，不需要再次复制。

实现中还需要区分 mm\_count 和 Page\.ref。mm\_count 表示有多少进程共同使用一个地址空间，主要用于 CLONE\_VM；Page\.ref 表示物理页的映射引用情况，用于管理 COW 等页面共享。两个计数分别控制不同层次的资源释放。

#### （5）处理复制失败并回收中间资源

fork 过程中可能在 VMA 分配、页表分配或映射建立阶段失败。COW 复制需要撤销已经建立的子映射，并将错误返回给上层。

copy\_range\_cow 的失败路径如下：

```C++
rollback:
    unmap_range(to, start, end);
    exit_range(to, start, end);
```

unmap\_range 解除目标范围内已经建立的映射，并减少对应页面引用；exit\_range 回收该范围中已经为空的页表结构。

如果整个 VMA 复制过程失败，dup\_mmap\_cow 清理目标地址空间的映射：

```C++
failed:
    exit_mmap(to);
    return ret;
```

copy\_mm 收到错误后，再完成根页表和 mm 的释放：

```C++
if (ret != 0) {
    exit_mmap(mm);
    put_pgdir(mm);
    mm_destroy(mm);
    return ret;
}
```

已清空的目标映射可以再次经过清理检查，根页表和 mm 则由调用方最终释放。

失败前已经调整过的父 PTE 可以保留只读 COW 状态。子映射撤销后，原页引用数随之减少；父进程再次写入时，cow\_resolve 根据剩余引用数恢复权限或建立副本。因此，回滚过程不需要逐项恢复父进程原来的可写状态，仍然能够保持正确的写入语义。

#### （6）与实际 fork、写入和退出流程配合

正式私有 fork 默认进入 dup\_mmap\_cow，因此用户程序调用 fork 后，会建立独立的地址空间管理结构，同时共享用户物理页。之后的用户写入、内核写回和进程退出，分别通过 cow\_resolve、copy\_to\_user 和 exit\_mmap 维护页面状态。

验证时，内核检查比较父子 PTE 指向的物理页、COW/W 标志及页面引用计数；用户程序则通过多代 fork 和变量修改检查数据隔离，并通过 wait 和退出检查资源回收。

最终，页面共享、首次写入分离、独占权限恢复和退出释放都通过了专项测试。由此形成了“fork 建立共享—写缺页解除共享—退出减少引用”的完整 COW 执行过程。

### 4\.6\.4 Dirty COW 原理与错误模拟方案

**负责人：**2412103\-唐健

#### （1）Dirty COW 漏洞原理

Dirty COW（CVE\-2016\-5195）是 Linux 内核中的一个典型写时复制漏洞，涉及私有映射、页面缓存和写入权限处理。正常情况下，进程通过私有映射访问共享页面时，内核应当遵循 COW 机制：写入发生后，为当前进程分配独立物理页面，避免修改其他进程或文件所使用的数据。

漏洞产生于内存管理过程中写保护检查与页面状态更新之间的竞争。以只读映射为例，内核在处理写入请求时需要检查页面权限，并在必要时执行 COW。但在特定并发条件下，页面映射状态可能发生变化，使写入路径错误地获得对原共享页面的写入能力，最终破坏原本应受保护的数据。

该漏洞的关键在于页面映射、写保护状态与实际写入路径之间的一致性。单纯检查用户页表权限，并不足以保证所有内核写入路径都遵守 COW 规则。

#### （2）当前 uCore 实现的适用条件分析

本实验的 uCore 已实现基于 `PTE_COW` 的写时复制机制。普通用户进程 fork 时，父子进程共享物理页面，原本可写的页面清除 `PTE_W` 并设置 `PTE_COW`。发生写缺页后，由 `cow_resolve()` 根据物理页引用计数决定复制页面或直接恢复写权限。

当前实验内核的 COW 实现主要围绕页表权限、物理页面引用计数和缺页处理展开，没有实现 Linux Dirty COW 所涉及的完整页缓存、`get_user_pages()` 写入标志处理及 `madvise()` 并发竞争机制。因此，直接在该内核中复现原始 Linux 漏洞缺少必要的机制基础。

结合现有实现，本实验选择构建一个独立的教学错误模型，重点模拟内核通过已经缓存的物理页面访问别名直接写入共享页面，绕过用户页表中的 COW 写保护这一问题。该模型能够展示页面映射权限与实际写入路径不一致时产生的数据隔离破坏。

#### （3）教学错误模型设计

模型使用两个独立的地址空间模拟父子进程。首先在父进程地址空间建立一个可读写页面，写入初始数据 `P`，随后调用 `dup_mmap_cow()` 建立子进程映射，使双方共享同一个物理页面。

内核通过 `page2kva()` 获取该物理页面的内核访问地址，并将其保存在 `alias` 中。此时父子进程的用户页表均已设置 COW 保护。

错误模拟阶段直接通过缓存的物理页面别名写入字符 `B`。由于该写入没有经过用户虚拟地址对应的页表权限检查，父子进程所映射的共享物理页面都会发生变化，最终双方读取到相同的错误数据。

修复阶段则通过子进程的用户虚拟地址执行写入，在写入前调用已有的 COW 处理接口，使子进程获得独立物理页面，再完成数据修改。最终父进程保留原始数据 `P`，子进程的数据变为 `F`，验证两个地址空间重新实现数据隔离。

### 4\.6\.5 Dirty COW 错误模拟与修复实现

**负责人：**2412103\-唐健

#### （1）错误模拟实现

错误模型实现于 `code/kern/process/proc.c` 中的 `check_cow_model()`，由 `LAB5_COW_CHECK` 宏控制，并在 `init_main()` 初始化阶段通过 `check_cow()` 调用。

首先创建两个独立的 `mm_struct`，分别表示父子进程地址空间，在父进程中建立可读写 VMA 和物理页面，并写入初始字符 `P`。随后调用 `dup_mmap_cow()`，使子进程映射共享同一个物理页面。

关键错误模拟代码如下：

```Plain Text
char *alias = page2kva(page);
alias[0] = 'P';

assert(dup_mmap_cow(child, source) == 0);

// BUG：通过缓存的内核物理页面别名直接写入
alias[0] = 'B';

// 父子进程都观察到共享页面被修改
assert(*(char *)page2kva(
    get_page(source->pgdir, va, NULL)) == 'B');

assert(*(char *)page2kva(
    get_page(child->pgdir, va, NULL)) == 'B');

cprintf("DIRTY MODEL vulnerable shared-page corruption reproduced\n");
```

这里的 `alias` 指向物理页面的内核直接映射地址。写入操作没有经过子进程的用户页表，因此即使用户 PTE 已经设置 COW，仍然能够修改共享物理页面。

该过程确定性地展示了绕过 COW 保护后产生的数据污染。

#### （2）修复实现

修复的核心是保证内核代用户写入时遵循与用户写入相同的 COW 处理规则。

本实验复用已有的 `copy_to_user()` 和 `cow_prepare_write()`，在正式写入前检查用户地址范围、VMA 写权限及页面映射状态。对于 COW 页面，先根据引用计数完成页面复制或权限恢复，再执行实际的数据写入。

关键代码如下：

```Plain Text
// 保存当前页表
uintptr_t saved_satp = read_csr(satp);

// 切换到子进程页表
write_csr(satp,
    ((uintptr_t)SATP_MODE_SV39 << 60) |
    (PADDR(child->pgdir) >> RISCV_PGSHIFT));

flush_tlb();

// 通过用户虚拟地址执行安全写入
assert(copy_to_user(child, (void *)va, "F", 1));

// 恢复原页表
write_csr(satp, saved_satp);
flush_tlb();

// 验证父子页面已经分离
assert(alias[0] == 'P');

assert(*(char *)page2kva(
    get_page(child->pgdir, va, NULL)) == 'F');

assert(get_page(child->pgdir, va, NULL) != page);
```

修复后，内核写入操作经过 COW 预处理，子进程获得独立物理页面，原共享页面保持不变。测试结束后，分别释放两个地址空间及其映射，并检查页面资源是否正确回收。

#### （3）运行与验证

本实验通过 `LAB5_COW_CHECK` 控制内核专项检查，并提供 `code/tools/test_challenge.py` 自动化测试脚本。脚本将当前代码复制到临时目录，启用 COW 检查配置，重新编译内核并启动 QEMU，根据串口输出判断测试结果。

在 WSL 项目目录中执行：

```Plain Text
cd /root/projects/NKU-OS-2026

python3 code/tools/test_challenge.py
```

脚本执行过程包括：

1. 创建临时项目副本，避免影响正常工作区。

2. 执行 `make -j4 build-cowtest DEFS+=-DLAB5_COW_CHECK`。

3. 启动 QEMU，运行内核及用户态 COW 测试。

4. 检查串口输出中的五个关键标记。

5. 保存构建日志、QEMU 日志和测试结果。

通过判定要求包括以下五项：

脚本还检查是否出现 `kernel panic` 或 `user panic`。全部条件满足后才输出 `PASS`，并在项目的 `report/logs/challenge/` 目录下保存 `cow-build.log`、`cow-qemu.log` 和 `result.json`。

![image\.png](images/image%201.png)

**最终结果：** 本实验完成了基于真实页表和物理页面映射的 Dirty COW 原理启发式错误模拟，并复用内核已有 COW 写入保护接口实现修复。通过父子进程页面内容和物理页面地址的对照，可以直接观察错误写入与修复后页面分离的区别。

---

## 4\.7 扩展练习 Challenge：用户程序预加载问题

**负责人：**2412103\-唐健

#### （1）用户程序的编译与预加载

Lab5 采用用户程序预加载机制。用户程序首先由工程构建系统单独编译和链接，生成对应的 ELF 可执行映像。随后，构建过程将用户程序映像作为二进制对象纳入内核链接过程，使其成为内核镜像的一部分。

在 `code/kern/process/proc.c` 中，工程通过以下宏定位已经嵌入内核的用户程序：

```Plain Text
#define KERNEL_EXECVE(x) ({                                    \
    extern unsigned char _binary_obj___user_##x##_out_start[], \
        _binary_obj___user_##x##_out_size[];                   \
    __KERNEL_EXECVE(#x, _binary_obj___user_##x##_out_start,    \
                    _binary_obj___user_##x##_out_size);        \
})
```

其中，*`binary_obj___user`*`<程序名>_out_start` 表示用户程序二进制映像的起始位置，*`binary_obj___user`*`<程序名>_out_size` 表示映像大小。这些符号由二进制对象的链接过程提供。

因此，用户程序在内核启动前已经完成编译和链接，并随内核镜像一起进入物理内存。内核启动后可以直接通过对应符号访问 ELF 映像，无须再从磁盘文件系统查找和读取可执行文件。

#### （2）用户地址空间的建立与程序加载

用户程序随内核进入物理内存，并不意味着它已经拥有独立的用户地址空间。真正的用户进程映像建立发生在内核启动后的进程执行阶段。

本实验的启动过程如下：

1. `init_main()` 创建负责启动用户程序的内核线程。

2. `user_main()` 根据当前构建配置选择需要执行的用户程序，通过 `KERNEL_EXECVE()` 获取对应 ELF 映像地址及长度。

3. `kernel_execve()` 将系统调用号、程序名称、名称长度、ELF 映像地址和大小放入 RISC\-V 参数寄存器，触发内核内部的 exec 分发。

4. `do_execve()` 接收参数并调用 `load_icode()`。

5. `load_icode()` 检查 ELF 文件头和程序头表，解析可加载的 `PT_LOAD` 段，为用户程序建立独立的 `mm_struct` 和页表。

6. 根据 ELF 段的虚拟地址和权限创建 VMA，分配物理页面，将 ELF 文件中的初始化数据复制到对应用户页面，并对 BSS 区域进行清零。

7. 建立用户栈，设置用户程序入口地址、用户栈指针及 Trapframe，完成后续返回用户态所需的执行现场。

其整体过程可以概括为：

```Plain Text
用户程序源代码
      |
      v
编译、链接生成 ELF
      |
      v
生成二进制对象并链接进内核
      |
      v
内核镜像启动并进入物理内存
      |
      v
init_main() 创建用户启动线程
      |
      v
user_main() 选择预加载程序
      |
      v
kernel_execve()
      |
      v
do_execve() / load_icode()
      |
      v
建立独立用户地址空间
      |
      v
加载 ELF 段、清零 BSS、建立用户栈
      |
      v
设置 Trapframe 并进入用户态
```

这里需要区分两个时间点：用户 ELF 映像随内核镜像进入物理内存发生在系统启动阶段；用户程序的独立虚拟地址空间及其页面映射则在执行 `load_icode()` 时建立。

#### （3）与常见操作系统程序加载方式的区别

常见操作系统通常通过文件系统加载可执行程序。例如 Linux 执行 `execve()` 时，内核根据文件路径找到对应的可执行文件，读取 ELF 文件头和程序段信息，再建立进程地址空间，并通过文件映射或按需调页等方式装入程序内容。

Lab5 的预加载方式省去了运行时文件系统查找、文件读取和存储设备访问等环节。用户程序在构建阶段已经被编译、链接并嵌入内核镜像，内核可以直接使用映像地址进行 ELF 解析和加载。

两种方式的主要区别如下：

#### （4）采用预加载机制的原因

Lab5 的主要教学目标是理解进程创建、虚拟内存管理、ELF 加载和用户态执行之间的关系。若在实验初期同时引入完整文件系统，还需要处理文件打开、读取、缓存和存储设备管理等问题，容易增加实验的实现复杂度。

预加载机制将用户程序的存储和定位过程前移到构建阶段，使实验能够集中考察内核如何解析 ELF 文件、建立用户地址空间、设置页面权限，以及通过异常返回机制进入用户态。

这种设计也使实验程序的运行环境更加确定，便于通过 `hello`、`testbss` 等基础用户程序检查加载结果。

**最终结果：** Lab5 通过将用户程序二进制映像预先链接进内核镜像，实现了无需文件系统参与的程序加载流程。内核启动后通过链接符号定位 ELF 映像，再由 `load_icode()` 建立独立用户地址空间并完成程序段加载、BSS 清零和用户栈初始化，最终进入用户态执行。

---



## 4\.8 分支任务：GDB 调试系统调用以及返回

**负责人：**2412566－曹子衿

### 4\.8\.1 调试思路与符号准备

我以 hello 中的 getpid 和 putc 为观察对象，分别检查无参数调用的返回值和带参数调用的数据传递。三个终端中，S 运行 QEMU，H 使用 Linux GDB 经 Rosetta remote 调试 amd64 QEMU，G 使用 RV64 GDB 连接 QEMU 的客体调试接口。H 的 pc 指向宿主指令，env\-\>pc 保存客体 PC；G 的 pc 直接对应 RISC\-V 指令。

本轮先清理旧对象并执行 make build\-hello，再同时加载 bin/kernel 和 obj/\_\_user\_hello\.out 的符号。会话脚本从 ELF 提取 \.text、两处 ecall 和 sret 地址，记录源码版本及哈希。内核与用户库都含有 syscall 名称，因此内核分发断点使用限定文件名或明确地址。

两个 GDB 交替控制同一个 QEMU 进程。H 暂停时，G 的远程请求处于等待；H 设置好断点并继续后，才由 G 单步目标指令。H 命中 helper、观察状态并继续，G 随后收到单步结果。

### 4\.8\.2 从 ecall 到内核入口

用户封装把调用号放入 a0，参数放入 a1～a5。G 停在 getpid 的 ecall 前，H 设置 helper\_raise\_exception 临时断点。单步后，QEMU 以异常号 8 退出当前翻译块，随后由 riscv\_cpu\_do\_interrupt\(\) 根据原特权级和 medeleg 选择处理分支。

在 S 态分支，QEMU 将原 PC 保存到 sepc，把异常号写入 scause，更新 SPP/SPIE/SIE，令客体 PC 指向 stvec，并将特权级设为 S。内核的 \_\_alltraps 保存寄存器形成 trapframe；exception\_handler\(\) 对 U 态 ecall 执行 tf\-\>epc \+= 4，再进入 syscall 分发。sys\_getpid\(\) 返回当前 PID，结果写入 tf\-\>gpr\.a0。

### 4\.8\.3 sret 与用户态恢复

内核完成处理后，RESTORE\_ALL 恢复用户寄存器和返回状态，执行 sret。QEMU 的 helper\_sret\(\) 读取 sepc 作为返回地址，按 SPP 确定返回特权级并更新中断状态；生成代码随后写回客体 PC。对照 G 中恢复后的 PC、a0 和 sp，可以把 QEMU 的 CPU 状态变化与用户可见结果对应起来。

本地 QEMU 4\.1\.1 的 helper\_sret\(\) 将 SPIE 清为 0；本报告按该版本源码和现场记录状态。

### 4\.8\.4 TCG 翻译及与 Lab2 的联系

运行时 helper 由 TCG 生成的宿主代码调用。补测时，我在 trans\_ecall\(\) 和 trans\_sret\(\) 设置断点，读取 ctx\-\>base\.pc\_next 与 opcode，并沿 generate\_exception\(\) 观察生成的操作。源码与证据的对应关系如下。

|QEMU 4\.1\.1 源码位置|作用|本轮观察|
|---|---|---|
|target/riscv/insn\_trans/trans\_privileged\.inc\.c:21–51|ecall/sret 译码及生成操作|命中 trans\_ecall、trans\_sret|
|target/riscv/translate\.c:87–94|保存客体 PC，生成异常 helper 调用|单步进入 generate\_exception，excp=8|
|target/riscv/op\_helper\.c:37–40、74–105|运行时提出异常、执行特权返回|命中两个 helper，读取 CPU 状态|
|target/riscv/cpu\_helper\.c:503 起|处理委托并更新异常入口 CSR|观察 U→S 切换和入口地址|

补测的 TCG IR 在 putc 地址下包含 call raise\_exception，在 sret 地址下包含 call sret。调用栈经过 tb\_gen\_code → gen\_intermediate\_code → translator\_loop → decode\_opc，说明断点位于翻译阶段。TB 缓存可复用已经生成的宿主代码，因此补测重新启动 QEMU，并在目标指令前设置翻译断点。

Lab2 的地址转换调试与这里共用 TCG/SoftMMU 执行环境。TCG 将客体指令变为宿主代码，客体内存访问再结合 MMU 索引、软件 TLB 和必要的页表遍历完成地址转换；本次由此区分了指令翻译与地址翻译两个过程。

### 4\.8\.5 提示词与调试调整

实际调试请求为：

```Plain Text
我需要完成lab5的分支任务：gdb 调试系统调用以及返回，
你需要查看实验指导文档，给我在mac终端下一步步操作的命令行工作流，
并且讲解预期观察结果。
```

同步 COW 后继续提出：

```Plain Text
同步这个版本，给出更新后完整的GDB实验工作流，参考目前的一些失败日志。
```

调试中，我把现场命令和输出交给 AI，核对目录、两层 PC、断点以及 CSR 的含义，再按建议重新观察。最初命令落在外层工作区，make 找不到 build\-hello；使用 docker exec \-w 和 make \-C 后，目录固定到 lab5/code。旧 ge 宏在 Ctrl\-C 后仍继续打印到站提示，修订后按实际 PC 决定是否进入下一阶段。长命令复制还曾混入换行，出现 finish 参数和日志路径错误，后来改为逐条输入与检查。

Apple Silicon 上的 amd64 调试曾出现宿主寄存器读取错误，之后使用 Rosetta 的 remote 接口完成 helper 跟踪。cow04a 已取得 getpid 的进入与返回证据，随后在 tb\_gen\_code 发生宿主 SIGSEGV；我保留现场并结束该进程，在 cow04b 补测 putc 和 TCG。两轮日志按阶段对应，调试结果整理见 5\.5 节。

---

# 五、测试与验证

## 5\.1 前置基础、系统调用及进程控制验证

**负责人：** 2412266\-杨滢

本部分使用课程提供的自动评分脚本，检查物理内存与页表管理、系统调用以及进程退出、让出 CPU 和终止等功能。在 code 目录执行：

```Plain Text
make grade
```

测试结果如下：

各测试程序均通过结果检查和输出检查，完整评分为 130/130，退出码为 0。结果表明，前置内存管理、用户态系统调用和进程控制功能能够正常配合运行。

![image\.png](images/image%207.png)

## 5\.2 用户进程加载与等待回收验证

**负责人：**2412103\-唐健

### （1）测试目的

本节主要验证用户进程从内核线程启动、ELF 程序加载、进入用户态到正常退出及资源回收的完整过程。重点检查以下内容：

1. 内核能够成功创建用户程序启动线程，并执行 `exec` 完成程序切换。

2. ELF 文件头和程序段能够正确解析，代码段、数据段及 BSS 区域能够正确装入用户地址空间。

3. 用户程序能够从 ELF 指定的入口地址进入用户态执行。

4. 用户进程退出后，父进程能够通过 `wait` 等待子进程结束、获取退出状态并回收进程资源。

5. 所有用户进程退出后，进程关系和物理内存分配状态能够恢复至预期状态。

### （2）测试方法与步骤

本次采用 uCore 自带的 `make grade` 自动评分脚本进行验证。该脚本将测试程序注入临时项目副本，分别构建并运行多个用户态测试程序，通过程序断言和预期输出检查进程创建、执行、退出及资源管理功能。

在 WSL 环境中进入项目目录，执行：

```Plain Text
cd /root/projects/NKU-OS-2026
make grade
```

测试主要围绕以下三个阶段展开。

**① 用户进程创建与 ELF 加载**

内核启动后，由 `proc_init()` 创建 `idleproc` 和 `initproc`。随后 `init_main()` 调用 `kernel_thread(user_main, NULL, 0)` 创建用户程序启动线程。

启动线程执行 `user_main()`，根据编译配置选择待运行的用户程序，通过 `KERNEL_EXECVE()` 获取预加载 ELF 映像，并调用 `kernel_execve()` 进入内核的 exec 处理流程。

`load_icode()` 负责检查 ELF 文件头、程序头表及各个可加载段的边界，为程序建立独立地址空间，根据 ELF 段权限建立 VMA 和页表映射，将文件数据复制到对应物理页面，并对页面进行清零处理，从而正确初始化 BSS 区域。

完成程序段加载后，内核建立用户栈，设置 Trapframe 中的用户栈指针和入口地址，切换至新建立的用户页表，为返回用户态执行做好准备。

通过 `hello` 和 `testbss` 两个测试程序，分别检查用户程序能否正常启动执行，以及 BSS 区域的初始化是否符合预期。

**② 用户进程退出与父进程等待**

用户程序执行结束后，通过 `exit` 进入进程退出流程。进程将自身状态设置为 `PROC_ZOMBIE`，记录退出码，并唤醒正在等待子进程的父进程。

父进程通过 `do_wait()` 检查子进程状态。当子进程尚未退出时，父进程进入 `PROC_SLEEPING` 状态，并设置 `WT_CHILD` 等待标记，通过 `schedule()` 让出处理器。

当子进程退出后，父进程被唤醒，重新检查子进程状态。发现目标子进程已经进入僵尸状态后，`do_wait()` 将退出码写回用户空间，随后从进程哈希表和父子关系链表中移除该进程，释放其内核栈及 PCB。

通过 `exit` 和 `spin` 等测试，检查用户进程退出、父进程等待及进程调度过程。

**③ 用户进程资源回收**

在 `init_main()` 中，创建用户程序启动线程前记录当前空闲物理页数量和内核分配器统计值：

```Plain Text
size_t free_pages_before = nr_free_pages();
size_t allocated_before = kallocated();
```

随后通过 `do_wait(0, NULL)` 循环等待并回收所有子进程及其后代进程。

所有子进程回收后，执行以下检查：

```Plain Text
assert(initproc->cptr == NULL && nr_process == 2);

assert(nr_free_pages() == free_pages_before);
assert(kallocated() == allocated_before);

cprintf("init check memory pass.\n");
```

其中，`nr_process == 2` 表示系统中只剩下 idle 和 init 两个进程；`initproc->cptr == NULL` 表示 init 已经没有待回收的子进程。通过空闲物理页数量和内核分配统计值的前后对比，检查用户进程退出后是否存在未释放的资源。

### （3）测试结果

本次官方自动评分结果如下：

官方评分脚本中，各测试项目的 `check result` 和 `check output` 均显示 `OK`。

![image\.png](images/image%204.png)

### （4）结果分析

从测试结果可以看出，用户进程启动链路能够正常完成。内核线程通过 `kernel_execve()` 进入 ELF 加载流程，`load_icode()` 完成程序段映射、数据初始化和用户栈建立，最终通过 Trapframe 设置实现用户态程序执行。

在进程退出阶段，父进程能够等待子进程结束，并在子进程进入僵尸状态后完成退出码获取和资源回收。对于尚未结束的子进程，父进程能够进入等待状态，并在收到子进程退出通知后继续执行。

此外，`init_main()` 中增加了对子进程关系、进程数量、空闲物理页数量及内核分配统计值的检查，为进程退出后的资源回收提供了进一步验证。

**本节测试结果表明，用户程序从内核启动、ELF 加载、用户态执行到退出等待和资源回收的完整流程能够正常运行，官方 Lab5 自动评分取得 130/130。**



## 5\.3 进程复制验证



**负责人：**2412566－曹子衿

### （1）测试目的与版本

验证普通 fork 的父子返回、独立页表和页面内容、CLONE\_VM 共享语义，以及创建失败、退出和等待后的资源恢复。

### （2）测试方法

页复制和 VMA 复制先通过独立真实内核检查，之后在完整进程链路上执行：

```Plain Text
python3 tools/test_fork_contract.py all
python3 tools/test_fork_accounting.py
```

驱动构建课程 forktest、forktree、exit、waitkill 并运行真实 QEMU/OpenSBI；专项副本增加页内容、引用和进程表断言，以及分配和发布失败注入。评分使用原 make grade，临时构建与日志保留在项目专用目录。

### （3）结果与资源核算

|检查项目|实际结果|
|---|---|
|普通 fork|32 个子进程完成；父取得正 PID，子 trapframe 的 a0 为 0|
|地址空间与内容|独立 mm、根页和用户页；初始内容一致，父子双向写隔离|
|只读保护|子进程用户态写 RX 页被终止，父页内容保持|
|内核线程与 CLONE\_VM|内核线程无用户 mm；共享路径同 mm/root，引用经历 1→2→1，子写对父可见|
|最后引用释放|父先脱离共享 mm 后，子退出释放最后引用，页面与元数据恢复|
|创建失败回收|14 个普通失败注入和 1 个共享发布失败通过；进程关系、引用、锁和资源恢复|
|生产入口收尾|forktest、forktree、exit、waitkill 均打印退出及内存检查通过标记|
|原自动评分|修复后 130/130，make=0、grade\.sh=0|

各次运行的资源采样如下。修复前的 SLOB 统计包含固定哨兵大小，修复后只统计真实空闲块；各行比较同一镜像、同一次运行的开始和结束。

|程序|PMM 空闲页（前→后）|SLOB 空闲字节（前→后）|活动对象（前→后）|
|---|---|---|---|
|修复前 forktest|31553→31550|7632→19920|2→2|
|修复前 forktree|31553→31551|7632→15824|2→2|
|修复后 forktest|31554→31554|3520→3520|2→2|
|修复后 forktree|31554→31554|3520→3520|2→2|

释放后的活动对象数已经恢复，但旧 SLOB 留存了完整空闲页，导致 PMM 数量减少。增加整页归还后，PMM、SLOB 和活动对象三项均恢复原值。分配器专项还检查了共享页上的存活对象、跨页合并、两端碎片、PMM 复用、大块分配和内存耗尽回滚。

### （4）结果分析

普通 fork 的执行现场、内存隔离和创建/回收路径均通过上述验证。原评分由 123/130 提升至 130/130，改动位于 SLOB 整页回收，init\_main 的资源断言保持原样。QEMU 串口中的 panic 和完成标记与退出码一起判读；受控停止记录在驱动日志中。

修复后评分输出为 Total Score: 130/130，make 和评分脚本退出码均为 0。表中各项资源检查与课程程序收尾结果共同确认了普通 fork 的复制和回收行为。

![image\.png](images/image%206.png)

> 图5\.3\-1 普通 fork 验证记录：32个子进程完成执行，退出及内存回收检查通过。
> 
> 

![image\.png](images/image%202.png)

> 图5\.3\-2 普通 fork 专项验证记录：独立映射、CLONE\_VM引用及失败回收检查通过。
> 
> 

![image\.png](images/image%203.png)

> 图5\.3\-3 SLOB整页回收修复后，原自动评分达到130/130，make及评分脚本退出码均为0。
> 
> 

## 5\.4 COW 测试

### 5\.4\.1 测试用例设计与预期结果

**负责人：**2412103\-唐健

### （1）测试目的

为验证 Copy on Write（COW）机制在多进程场景下的正确性，设计内核态和用户态两组测试。

内核态测试主要检查页面共享、PTE 权限标记、物理页引用计数、写时复制及页面回收；用户态测试通过实际的 `fork()`、`waitpid()` 和内存写入，检查父子进程之间的数据隔离，以及多代进程创建时 COW 行为是否正确。

### （2）测试用例设计

**① 多进程共享页面与引用计数**

在内核态创建三个独立地址空间，分别代表父进程及两个子进程。父进程首先建立一个可写页面和一个真正只读页面，随后连续调用两次 `dup_mmap_cow()`。

检查三个地址空间中的对应 PTE 是否指向相同物理页面，并检查 `Page.ref` 的变化。

预期结果：

- 三个进程的可写页面均指向同一物理页，引用计数为 3。

- 可写页面的 PTE 均设置 `PTE_COW`，同时清除 `PTE_W`。

- 真正只读页面保持只读，不设置 `PTE_COW`。

- 对真正只读页面调用 `cow_resolve()` 应返回错误，不能错误地赋予写权限。

**② 父子进程写入隔离**

在共享页面的基础上，分别触发子进程和父进程的 COW 处理。

首先调用 `cow_resolve()` 处理第一个子进程的写入，检查其是否获得新的物理页面，同时保留原页面的数据。随后修改子进程页面内容，再处理父进程的写入。

预期结果：

- 子进程写入时分配新页面，原页面内容保持不变。

- 父进程写入时也获得独立页面。

- 父子进程修改各自的数据后，互不影响。

- 剩余进程独占原页面时，写入可以直接恢复原页面的写权限，无须再次分配物理页。

**③ 多代 fork 与用户态数据隔离**

通过新增的 `code/user/cowtest.c` 进行实际用户态测试。

程序连续执行 32 轮父子进程创建，每轮由子进程继续创建一个孙进程。使用全局变量 `value` 检查不同进程之间的数据变化：

```Plain Text
static volatile int value = 7;

/* 子进程 */
assert(value == 7);
value = 11;

/* 孙进程 */
assert(value == 11);
value = 19;
exit(0);

/* 子进程等待孙进程 */
assert(waitpid(next, &status) == 0 && status == 0);
assert(value == 11);

/* 父进程等待子进程 */
assert(waitpid(pid, &status) == 0 && status == 0);
assert(value == 7);
```

预期结果：

- 子进程能够读取父进程创建时的初始值。

- 孙进程继承子进程当时的数据状态。

- 孙进程修改变量后，不影响子进程。

- 子进程修改变量后，不影响父进程。

- 进程退出码能够通过 `waitpid()` 正确获取。

该测试重复执行 32 轮，用于检查多次 fork 后的页面隔离是否保持一致。

**④ 只读页面保护与退出码写回**

在用户态测试的最后，再创建一个子进程，尝试通过 `_start` 地址修改程序代码段：

```Plain Text
if (pid == 0) {
    *(volatile unsigned char *)(uintptr_t)_start = 0;
    exit(0);
}

int status = 0;
assert(waitpid(pid, &status) == 0 && status != 0);
```

预期结果：

- 子进程对真正只读代码页的写入不能成功。

- 非法写入触发相应异常，子进程以非零退出状态结束。

- 父进程能够正常等待子进程并取得退出状态。

该用例同时覆盖 `waitpid()` 的退出码写回路径。由于退出码可能写入父进程的 COW 页面，因此还可以检查内核通过 `copy_to_user()` 写用户空间时的 COW 处理。

**⑤ 页面回收验证**

所有测试完成后，释放三个测试地址空间，检查共享页面、只读页面以及写时复制产生的新页面的引用计数。

预期结果：

- 所有测试页面的引用计数最终归零。

- 已分配的测试页面得到释放。

- `nr_free_pages()` 恢复到测试开始前的数值。

- 不发生重复释放或资源泄漏。

### （3）测试结果判定

上述测试分别由内核自检函数 `check_cow()` 和用户态程序 `cowtest.c` 完成。内核测试直接检查物理页和页表状态，用户态测试检查进程实际运行结果，两者共同覆盖 COW 的核心行为。

---

### 5\.4\.2 写缺页、共享映射与权限保护验证

**负责人：** 2412266\-杨滢

#### （1）测试目的与方法

本节检查 COW 在共享页面、处理写入和保护只读区域时的行为。测试包括内核检查和用户程序两部分：内核检查直接比较物理页、PTE 标志及引用计数；用户程序通过实际写入验证异常处理和返回过程。

在 code 目录执行：

```Plain Text
python3 tools/test_challenge.py
```

脚本启用 LAB5\_COW\_CHECK，构建并运行 cowtest。内核启动后先执行 check\_cow，再进入用户程序完成实际 fork 和写入测试。

#### （2）共享映射与页表权限检查

测试首先创建一个父地址空间，为它建立一个可写页和一个只读页，再连续创建两个共享这些页面的子地址空间。

```Plain Text
for (size_t i = 1; i < 3; i++)
    assert(dup_mmap_cow(spaces[i], parent) == 0);

assert(page_ref(shared) == 3 && page_ref(readonly) == 3);
```

复制完成后，检查三个地址空间中的 PTE：

```Plain Text
assert(pte2page(writable_pte) == shared);
assert((writable_pte & (PTE_COW | PTE_W)) == PTE_COW);

assert(pte2page(readonly_pte) == readonly);
assert(!(readonly_pte & (PTE_COW | PTE_W)));
```

可写页的三个映射指向同一物理页，引用数为 3，说明复制时建立的是共享映射。各映射的 W 位被清除、COW 位置 1，使后续写入能够触发缺页处理。

只读页也保持共享，但没有添加 COW 标志。这样，普通只读页和暂时只读的 COW 页在页表中具有不同状态，内核可以据此决定是否允许写入后恢复权限。

#### （3）共享页复制与独占页权限恢复

测试将共享页的初始内容设置为 P，随后对第一个子地址空间调用 cow\_resolve，检查其取得了不同于原页的新物理页，并且新页保留原有内容：

```Plain Text
assert(cow_resolve(spaces[1], rw) == 0);

struct Page *child =
    pte2page(*get_pte(spaces[1]->pgdir, rw, 0));

assert(child != shared);
assert(*(char *)page2kva(child) == 'P');
```

将子页修改为 C 后，再对父进程的映射解除 COW，并将父页修改为 N。此时检查三个地址空间分别保留自己的数据：

当原共享页只剩最后一个引用时，再次调用 cow\_resolve：

```Plain Text
assert(page_ref(shared) == 1);
assert(cow_resolve(spaces[2], rw) == 0);

assert(pte2page(*get_pte(spaces[2]->pgdir, rw, 0)) == shared);
```

处理后物理页地址保持不变，说明独占页面可以直接恢复写权限，无需再次分配和复制。

#### （4）真正只读页面的保护

内核检查对只读页面调用 cow\_resolve，确认返回 \-E\_INVAL。用户程序进一步创建子进程，让它向程序入口所在代码页写入：

```Plain Text
if (pid == 0) {
    *(volatile unsigned char *)(uintptr_t)_start = 0;
    exit(0);
}

int status = 0;
assert(waitpid(pid, &status) == 0 && status != 0);
```

代码页具有只读属性，写入后子进程异常退出，父进程通过 waitpid 取得非零退出状态。这个结果说明，COW 处理保留了真正只读页面的保护，没有将所有写缺页都转换为可写映射。

#### （5）测试结果分析

内核检查完成后输出：

```Plain Text
COW kernel checks PASS
```

用户程序完成实际写入和只读保护检查后输出：

```Plain Text
COW user multigeneration isolation readonly wait-copyout PASS
```

测试脚本最终返回 PASS。结合页面身份、权限标志和用户程序执行结果，可以确认共享页在写入时正确分离，独占页能够恢复权限，真正只读页仍然受到保护。

![image\.png](images/image%205.png)

---

### 5\.4\.3 父子隔离、多次 fork 与资源回收

**负责人：** 2412266\-杨滢

#### （1）多代 fork 与数据隔离测试

用户测试程序 cowtest 使用初值为 7 的全局变量 value，连续执行 32 轮多代 fork。每一轮包含父进程、子进程和孙进程，分别检查数据继承与修改后的隔离情况。

具体执行过程如下：

核心测试代码如下：

```Plain Text
if (pid == 0) {
    assert(value == 7);
    value = 11;

    int next = fork();
    assert(next >= 0);

    if (next == 0) {
        assert(value == 11);
        value = 19;
        exit(0);
    }

    int status = -1;
    assert(waitpid(next, &status) == 0 && status == 0);
    assert(value == 11);
    exit(0);
}

int status = -1;
assert(waitpid(pid, &status) == 0 && status == 0);
assert(value == 7);
```

孙进程能够继承子进程修改后的值，说明再次 fork 时复制的是当前地址空间状态。孙进程退出后，子进程仍读到 11；子进程退出后，父进程仍读到 7，说明后代的修改不会反向影响祖先进程。

将上述过程重复 32 次，可以连续检查页面共享、写入分离和退出回收之间的配合。

#### （2）等待与退出码写回验证

父进程和子进程都使用栈变量 status 接收后代的退出码：

```Plain Text
int status = -1;
assert(waitpid(pid, &status) == 0 && status == 0);
```

这一操作经过系统调用、do\_wait 和 copy\_to\_user，将内核保存的退出码写入用户地址空间。测试同时检查 waitpid 的返回值和退出码，确认等待、唤醒及用户写回过程正常。

该路径与 COW 的用户写入准备机制配合，使内核在写回用户数据时也遵守页面权限与隔离规则。

#### （3）物理页引用与资源回收检查

内核 COW 检查结束时，逐个销毁测试地址空间，并检查测试页的引用数及空闲物理页数量：

```Plain Text
for (size_t i = 0; i < 3; i++) {
    exit_mmap(spaces[i]);
    put_pgdir(spaces[i]);
    mm_destroy(spaces[i]);
}

assert(page_ref(shared) == 0 && page_ref(readonly) == 0);
assert(page_ref(child) == 0 && page_ref(private_parent) == 0);
assert(nr_free_pages() == free_before);
```

引用数归零，说明共享映射和私有副本对应的页面引用均已释放；空闲页数量恢复，说明本次创建的用户页和页表资源已经回收。

真实用户程序结束后，init\_main 继续检查进程关系与空闲页数量：

```Plain Text
assert(initproc->cptr == NULL && nr_process == 2);
cprintf("all user-mode processes have quit.\n");

assert(nr_free_pages() == free_pages_before);
assert(kallocated() == allocated_before);

cprintf("init check memory pass.\n");
```

其中，子进程链表为空、进程数量恢复为 2，表明用户后代已被回收，系统保留 idle 和 init。空闲物理页数量与启动用户程序前一致，验证了这次多代 fork 和退出过程中物理内存的回收结果。

#### （4）测试结果分析

本次运行输出如下：

```Plain Text
COW user multigeneration isolation readonly wait-copyout PASS
all user-mode processes have quit.
init check memory pass.
```

结果文件中的 passed 为 true，测试脚本输出 PASS。

32 轮多代 fork 中，父、子、孙进程的数据保持独立，等待和退出码写回正常完成，所有用户进程退出后空闲页数量恢复。测试表明，COW 页面能够在多次复制和修改后继续保持正确的引用关系，并在进程结束时完成回收。

![image\.png](images/image.png)

### 5\.4\.4 错误模拟与修复前后对照

**负责人：2412103\-唐健**

#### （1）测试目的

本节通过独立的 Dirty COW 类教学模型，模拟共享物理页面时内核使用旧物理页别名进行写入所造成的数据污染，并验证修复路径能否正确执行 COW 分离。

测试重点在于观察共享页面在错误写入前后的数据变化，以及通过 `copy_to_user()` 进入正常 COW 处理后，能否恢复父子进程之间的数据隔离。

#### （2）错误场景模拟

在 `code/kern/process/proc.c` 的 `check_cow_model()` 中建立两个独立地址空间，分别代表源进程和子进程。

首先在源地址空间分配一个可读写页面，将其初始内容设置为字符 `P`。随后调用 `dup_mmap_cow()` 建立子进程映射，使两个地址空间共享同一个物理页面。

此时两个进程的用户页表都已经将该页面设置为只读 COW 状态，但内核仍然可以通过 `page2kva()` 获取对应物理页面的内核虚拟地址。

错误模拟代码如下：

```Plain Text
char *alias = page2kva(page);
alias[0] = 'P';

assert(dup_mmap_cow(child, source) == 0);

/* 错误模拟：通过内核物理页别名直接写入 */
alias[0] = 'B';

assert(*(char *)page2kva(
    get_page(source->pgdir, va, NULL)) == 'B');

assert(*(char *)page2kva(
    get_page(child->pgdir, va, NULL)) == 'B');
```

这里模拟的是内核持有的物理页别名绕过用户页表权限检查的情况。

由于父子进程仍然共享同一个物理页面，直接通过内核别名写入时，两个进程读取到的内容都会变成 `B`。用户页表中的只读权限并不能阻止这种内核侧的直接写入。

如果只检查用户 PTE 是否清除了写权限，就可能遗漏这种内核写入路径带来的数据污染。

#### （3）修复方案与实现

针对上述问题，修复路径要求内核在执行具有用户虚拟地址语义的写入操作前，先根据目标进程的地址空间检查映射权限，并完成必要的 COW 分离。

本次教学模型直接复用已有的 `copy_to_user()` 和 `cow_prepare_write()`，不再通过旧物理页别名直接修改共享页面。

修复代码如下：

```Plain Text
/* 保存当前页表 */
uintptr_t saved_satp = read_csr(satp);

/* 切换到子进程页表 */
write_csr(satp,
    ((uintptr_t)SATP_MODE_SV39 << 60) |
    (PADDR(child->pgdir) >> RISCV_PGSHIFT));

flush_tlb();

/* 通过正常用户空间写入接口修改子进程页面 */
assert(copy_to_user(child, (void *)va, "F", 1));

/* 恢复原页表 */
write_csr(satp, saved_satp);
flush_tlb();

/* 检查父子页面已经分离 */
assert(alias[0] == 'P');

assert(*(char *)page2kva(
    get_page(child->pgdir, va, NULL)) == 'F');

assert(get_page(child->pgdir, va, NULL) != page);
```

修复过程主要包含以下几个步骤：

1. 保存当前页表，并切换到子进程的页表。

2. 调用 `copy_to_user()`，通过 `cow_prepare_write()` 检查目标页面的写入权限。

3. 发现目标页面处于 COW 状态后，执行 `cow_resolve()`，为子进程分配独立页面并复制原有数据。

4. 在新页面上完成写入，原共享页面保持不变。

5. 恢复原页表，并刷新 TLB，保证后续地址转换使用正确的页表状态。

修复后，父进程仍然读取到 `P`，子进程读取到 `F`，两个进程的页面映射已经指向不同的物理页面。

#### （4）修复前后对照

错误模拟阶段能够确定性地观察到共享页面污染；修复阶段通过正常 COW 写入路径完成页面分离，验证了内核写用户空间时也需要遵守 COW 的页面隔离规则。

#### （5）自动化验证与结果判定

为减少手动构造测试环境的工作量，编写 `code/tools/test_challenge.py` 作为专项验证脚本。

在项目根目录执行：

```Plain Text
cd /root/projects/NKU-OS-2026

python3 code/tools/test_challenge.py
```

脚本首先将 `code` 目录复制到临时测试目录，避免专项测试产生的构建文件影响原项目，然后执行：

```Plain Text
make -j4 build-cowtest DEFS+=-DLAB5_COW_CHECK
```

构建成功后，脚本启动 QEMU：

```Plain Text
qemu-system-riscv64 \
    -machine virt \
    -nographic \
    -bios default \
    -kernel bin/ucore.img
```

脚本通过串口输出检查以下五个关键标记：

只有上述标记全部出现，且日志中不存在 `kernel panic` 和 `user panic`，脚本才将本次专项验证判定为 `PASS`。

脚本自动保存以下文件：

```Plain Text
report/
└── logs/
    └── challenge/
        ├── cow-build.log
        ├── cow-qemu.log
        └── result.json
```

其中，`cow-build.log` 保存构建过程，`cow-qemu.log` 保存 QEMU 串口输出，`result.json` 保存专项测试的最终判定结果。

#### （6）结果分析

通过上述错误模型，可以观察到用户页表权限与内核直接访问物理页面之间的区别。当多个进程共享同一物理页面时，内核如果绕过正常的用户空间写入接口，直接使用物理页别名修改内容，就可能破坏进程间的数据隔离。

修复路径复用了现有的 COW 处理机制，使内核写入用户空间时同样执行权限检查和必要的页面分离。通过对父子进程页面内容及物理页映射的检查，可以验证修复前后的行为差异。



此外，课程 `make grade` 自动评分结果为 **130/130**，说明标准实验评分项目全部通过。该评分与上述 COW 专项脚本分别提供证据，COW 专项的最终结论以 `result.json` 和 QEMU 串口日志为准。



## 5\.5 分支任务：GDB 调试验证

**负责人：**2412566－曹子衿

### （1）环境与构建

清理旧对象后执行 make build\-hello，退出码为 0。G 加载 RV64 内核与 hello 符号，H 加载项目内 QEMU 4\.1\.1 调试构建的符号和源码，分别连接 1235、1236 端口。

|本轮符号位置|地址|
|---|---|
|hello \.text|0x800020|
|getpid ecall / 返回指令|0x800096 / 0x80009a|
|putc ecall / 返回指令|0x8000aa / 0x8000ae|
|内核 exception\_handler|0xffffffffc0200c58|
|内核 syscall|0xffffffffc020589c|
|内核 sys\_putc|0xffffffffc0205854|
|sret|0xffffffffc0200e6e|

两轮调试使用同一版本的内核和 hello 构建产物。以下按 getpid、putc 和 TCG 三组展示，结合寄存器表与截图说明观察结果；两轮调试的中断与重启过程见 4\.8\.5。

### （2）getpid：异常进入、分发和返回

G 在 getpid 的 ecall 前记录 PC、sp 和 a0～a5；H 设置 helper\_raise\_exception 临时断点，再由 G 单步。命中后读取 env，接着跟踪 riscv\_cpu\_do\_interrupt\(\)。核心命令为：

```Plain Text
# H：G 已停在目标 ecall 后设置
 tbreak helper_raise_exception
 continue
# G
 si
# H：命中后
 set $guest_env = env
 p exception
 p/x $guest_env->pc
 p $guest_env->priv
 tbreak riscv_cpu_do_interrupt
 continue
 finish
 hs
```

图 5\-3 显示运行时异常 helper 的调用栈；图 5\-4 显示异常分发后四项状态比较均为 1。

![gdb\-ecall\-helper\.png](images/gdb-ecall-helper.png)

![gdb\-trap\-csr\.png](images/gdb-trap-csr.png)

|观察点|实际记录|
|---|---|
|用户 ecall 前|PC=0x800096，sp=0x7fffffe0，a0=18，a1～a5=0|
|异常 helper|exception=8，env\.pc=0x800096，priv=0，medeleg\[8\]=1|
|异常分发后|priv=1，sepc=0x800096，scause=8，PC=0xffffffffc0200da0=stvec BASE|
|内核 syscall|current PID=2，tf\.epc=0x80009a，调用号 a0=18|
|sret 前|PC=0xffffffffc0200e6e，a0=2，sp=0x7fffffe0，sepc=0x80009a，SPP=0|
|helper\_sret 返回|retpc=0x80009a，priv=0；mstatus由0x8000000000046020变为0x8000000000046002|
|用户恢复|PC=0x80009a，a0=2，sp=0x7fffffe0；三项比较均为1|

![gdb\-sret\-helper\.png](images/gdb-sret-helper.png)

![gdb\-getpid\-return\.png](images/gdb-getpid-return.png)

图 5\-3 至图 5\-6 展示了异常进入和返回过程。异常入口负责保存故障指令地址，内核将 epc 前移 4；返回时由 trapframe 恢复 PID 和用户栈，最终从下一条指令继续。

### （3）putc：参数数组与返回值

cow04b 从 hello 的第一个字符开始补测 putc。在用户 ecall 前，a0=30，a1=0x48，对应字符 H。进入内核后，trapframe 保存相同参数。sys\_putc 第一条指令前，a0 指向参数数组 0xffffffffc04c2d58，数组首项仍为 0x48，其余四项为 0。图 5\-7 展示了这次数据对应。

![gdb\-putc\-args\.png](images/gdb-putc-args.png)

sret 前 a0=0，sp=0x7ffffef0，sepc=0x8000ae；单步后 PC=0x8000ae，返回值和用户 sp 均符合比较条件。随后 detach 让 hello 继续执行，串口检查得到以下输出。

```Plain Text
Hello world!!.
I am process 2.
hello pass.
all user-mode processes have quit.
init check memory pass.
Serial required output: PASS
```

![gdb\-hello\-complete\.png](images/gdb-hello-complete.png)

图 5\-7、图 5\-8 分别展示参数传递和程序收尾。用户封装的调用号、trapframe 参数、内核 C 参数数组和用户返回值逐项对应。

### （4）TCG：翻译断点和中间表示

补测使用新 QEMU 进程并开启 \-d in\_asm,op。G 停在 putc 的 ecall 前，H 设置 tbreak trans\_ecall 后继续，再由 G 单步；返回阶段采用同样顺序设置 trans\_sret。

|翻译停点|客体地址|opcode|观察结果|
|---|---|---|---|
|trans\_ecall|0x8000aa|0x00000073|进入generate\_exception，excp=8|
|trans\_sret|0xffffffffc0200e6e|0x10200073|源码生成gen\_helper\_sret并结束当前TB|

![gdb\-trans\-ecall\.png](images/gdb-trans-ecall.png)



![gdb\-trans\-sret\.png](images/gdb-trans-sret.png)

图 5\-9、图 5\-10 展示两处翻译断点的命中与调用栈。补测返回后的 PC=0x8000ae、a0=0，两个比较均为 1。对应地址的 TCG 中间表示摘录如下：

```Plain Text
---- 00000000008000aa
movi_i64 pc,$0x8000aa
movi_i32 tmp0,$0x8
call raise_exception,$0x8,$0,env,tmp0

---- ffffffffc0200e6e
movi_i64 pc,$0xffffffffc0200e6e
call sret,$0x0,$1,pc,env,pc
```

上面的 $0x8 是该 IR 调用格式中的标志字段；本次异常号 8 同时由 generate\_exception 的 excp、helper 参数和 scause 确认。中间表示中的 helper 调用与运行时断点相互对应，补齐了指令译码、生成操作和实际执行三个层次。

### （5）结果分析

getpid 已观察到 U→S 异常委托、系统调用号分发、PID 写回和 S→U 返回；putc 已核对字符参数的完整传递与返回 0；TCG 补测命中两条指令的翻译函数，并取得相应 IR。cow04a 在完成 getpid 后发生宿主 SIGSEGV，后续 putc、正常输出和翻译证据来自重新启动的 cow04b。上述截图、寄存器表和输出摘录共同呈现了各阶段的实验结果。

---

# 六、实验总结与收获

## 6\.1 对操作系统的理解

#### **2412266\-杨滢：**

1. 系统调用与进程生命周期

系统调用在本实验中表现为用户库设置参数寄存器、执行 ecall，内核保存现场并处理请求，最后通过 sret 返回用户态。我认识到，特权级切换之外，还需要正确完成栈切换、参数传递和返回位置设置。例如，ECALL 处理后需要将 epc 增加 4，而 COW 写缺页处理后应保留 epc，重试原来的写指令。

进程退出也有明确的顺序。do\_exit 释放用户地址空间、保存退出码并设置僵尸态，父进程再通过 do\_wait 回收内核栈和 PCB。这使我理解了僵尸态的作用，以及进程停止执行和资源最终释放之间的区别。

2. COW、引用计数与内存隔离

COW 将页面复制推迟到实际写入时。fork 后父子进程先共享物理页，写入时再建立私有副本，既减少复制开销，又保持数据隔离。其中，VMA 记录逻辑访问权限，PTE 的只读和 COW 标志用于触发写缺页，两者共同决定写入是否合法。

资源回收还需要区分 mm\_count 和 Page\.ref：前者管理地址空间的使用者，后者管理物理页的映射引用。修改页表后也要刷新 TLB，使处理器使用新的映射和权限。通过这些实现，我对共享资源的生命周期和地址转换缓存有了更直观的认识。

3. 进一步学习的知识点

本实验采用单 hart 环境，通过关中断保护关键操作。多核系统还需要考虑锁、原子操作、内存可见性和跨核 TLB 失效通知。

虚拟内存中的页面置换、交换空间、按需调页、文件映射和页缓存同样重要。后续可以进一步学习这些机制如何与缺页处理、文件系统及进程管理配合，形成更完整的操作系统。



#### **2412566－曹子衿：**

|实验内容|对应的操作系统原理|本次理解|
|---|---|---|
|copy\_range、dup\_mmap|虚拟地址空间与物理内存映射|相同虚拟地址可以映射到不同物理页；普通fork复制内容，COW先共享再按写入分离|
|copy\_mm、CLONE\_VM|资源共享与引用计数|进程执行现场独立于mm的共享策略，最后一个引用决定地址空间释放时机|
|do\_fork、do\_exit、do\_wait|进程状态转换与资源生命周期|创建时先准备后发布，退出时释放mm，等待时回收PCB与内核栈|
|ecall、trapframe、sret|特权级、异常入口与上下文恢复|调用号和参数经寄存器进入内核，返回值经trapframe恢复；sepc控制继续执行的位置|
|TCG与SoftMMU|指令执行与地址转换|模拟器把指令翻译为宿主代码，同时为客体内存访问提供MMU/TLB语义|

本次实验加深了我对资源回收的理解。用户页释放后，内核分配器仍可能保有可复用缓存，PMM空闲页与活动对象数量分别反映不同层次的状态。将两者与SLOB空闲区一起核算，才能定位fork收尾时的页数差额。

课程原理中的多核同步、抢占式并发、文件系统按需装载和换页机制，在本次代码中尚未展开。当前发布临界区沿用单hart条件，用户ELF随镜像预加载；后续引入多核和按需调页时，地址空间锁、页引用和TLB维护还需要相应扩展。



#### **2412103－唐健：**

本次实验让我对操作系统中进程管理和内存管理的配合有了更深入的认识。

1. **用户进程创建与程序加载**

通过实现 `kernel_thread()`、`load_icode()` 和 `do_execve()`，我理解了用户程序从内核启动到进入用户态的完整过程，包括 ELF 解析、地址空间建立、程序段加载、用户栈初始化以及 Trapframe 设置。同时也了解了实验采用的用户程序预加载机制，即程序在构建阶段被嵌入内核镜像，启动后再加载到独立的用户地址空间。

2. **进程退出与资源回收**

通过实现 `do_wait()`，我进一步理解了进程退出和资源释放之间的关系。子进程退出后进入僵尸态，保留退出码供父进程获取，父进程完成等待后再释放其内核栈和 PCB。这让我认识到，进程状态转换与资源释放时机需要严格配合，才能避免内存泄漏和重复释放。

3. **COW 与内存保护**

通过 COW 和 Dirty COW 教学模型，我理解了进程共享物理页面时的隔离问题。父子进程可以暂时共享页面，在发生写入时再进行复制；同时，内核直接访问物理页面也需要考虑原有映射关系，不能忽略 COW 保护。通过 `copy_to_user()` 复用正常的 COW 处理路径，我进一步认识到内存权限检查、页面引用计数和资源回收之间的联系。





## 6\.2 AI 协作开发的经验

#### **2412266\-杨滢：**

1. 用明确的行为规格描述任务

系统调用模块需要明确调用号、参数寄存器、返回值位置和 epc 的处理方式；进程退出模块需要明确资源释放顺序、父进程唤醒条件和子进程托管规则；COW 则需要说明页表标志、引用计数以及失败后的回收责任。

将这些要求整理到 RELY、GUARANTEE 和 SPECIFICATION 中，可以把较大的任务拆成可检查的行为，也便于对照源码判断实现是否符合要求。

2. 围绕状态变化和资源归属检查代码

阅读生成代码时，我重点关注状态在什么位置改变，以及资源由谁申请、由谁释放。例如，退出进程何时切换页表，子进程何时发布为可运行状态，COW 新页映射失败后如何释放，都会影响系统能否长期正确运行。

这种检查方式比只看函数是否有返回值更有效。特别是操作系统代码中，正常路径能够运行，还需要保证失败路径不会遗留页面、页表或错误的引用关系。

3. 结合源码、反汇编和运行结果定位问题

自动评分可以帮助发现问题，但分数本身不能直接说明原因。除零测试出现输出差异时，通过检查源码和反汇编，发现编译器将除法表达式优化成了比较与分支，没有生成预期的除法指令。调整该测试的编译方式后，实际指令和运行结果才与测试目标一致。

这次经历让我认识到，排查问题需要沿着“源码—编译结果—处理器执行—程序输出”的过程逐步分析，不能只根据某一条错误信息判断是内核逻辑有问题。

4. 让测试对应需要证明的性质

COW 测试既要观察父子进程修改数据后是否互不影响，也要检查它们在写入前是否共享同一物理页。因为普通深复制同样能够实现数据隔离，仅检查变量值还不足以说明延迟复制生效。

因此，我结合页表标志、物理页地址、引用计数、多代 fork 和退出后的空闲页数量进行验证。通过这些检查，可以分别确认共享、写入分离和资源回收三个阶段的行为，也使报告中的结论有具体依据。

本次实验让我逐渐形成了先明确接口和状态关系，再分析关键实现，最后用运行证据验证的开发方式。AI 能够帮助组织思路和生成代码，而对执行过程、资源生命周期和测试结果的理解，仍需要自己结合实验逐项确认。



#### **2412566－曹子衿：**

我把模块三拆成页复制、VMA复制、地址空间与进程创建三个任务，在Prompt中分别给出接口、成功后的状态和失败资源的归属。这样的拆分使每次修改都能对应到一组检查；上层清理也能够覆盖下层已经完成的部分复制。

双重GDB中，AI主要帮助我把操作步骤与源码位置联系起来。遇到等待、断点未到或复制命令出错时，我提供PC、寄存器和原始日志，再核对属于哪一层调试器。旧宏在Ctrl\-C后仍显示到站提示，让我开始把实际PC和比较结果作为继续操作的依据；SLOB问题则通过资源探针区分活动对象和缓存留存。



#### **2412103－唐健：**

本次开发中，我先明确负责模块的函数接口和成员分工，再让 AI 结合实际源码完成实现。遇到评分失败时，我根据断言定位到 `do_wait()` 的错误返回值约定，并通过修改后重新运行评分验证。COW 测试中，我也结合物理页地址、引用计数和父子进程数据变化检查实现效果。这让我认识到，AI 可以提高开发效率，但最终仍需通过真实源码和运行结果判断实现是否正确，通过不断迭代实现功能的完善。



