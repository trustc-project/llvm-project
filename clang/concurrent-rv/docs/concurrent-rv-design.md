# Concurrent-RV（TrustC 并发运行时验证工具）完整设计文档

> 版本基线：LLVM/Clang 15.0.2 fork（TrustC），`clang/concurrent-rv/` 目录，分支 `nudt_concurrentRuntime`。
> 本文档基于对源码的逐文件分析写成，覆盖工具的全部设计、数据流、算法与实现细节，可作为研究进展报告、论文写作、二次开发的底稿。

---

## 目录

1. [工具定位与总体目标](#1-工具定位与总体目标)
2. [总体架构与数据流](#2-总体架构与数据流)
3. [三种监测模式与编译器选项](#3-三种监测模式与编译器选项)
4. [规约语言 .mop 语法与语义](#4-规约语言-mop-语法与语义)
5. [Driver 层设计（Clang.cpp / Options.td / Gnu.cpp）](#5-driver-层设计)
6. [Java 工具链：cmop（JavaMOP fork）](#6-java-工具链-cmop)
7. [Java 工具链：rv-monitor 与 CPattern 代码生成器](#7-java-工具链-rv-monitor-与-cpattern-代码生成器)
8. [Aspect 中间语言（.ah）与 ANTLR 解析器](#8-aspect-中间语言ah-与-antlr-解析器)
9. [插桩插件 libConcurrentRV.so：ASTMatcher 匹配层](#9-插桩插件-libconcurrentrvso-astmatcher-匹配层)
10. [插桩插件：CXXAstTransform AST 变换层](#10-插桩插件-cxxasttransform-ast-变换层)
11. [并发事件插桩细节（conc-\* 系列 handler）](#11-并发事件插桩细节)
12. [main 函数注入与探测器使能机制](#12-main-函数注入与探测器使能机制)
13. [运行时监视器 I：PATTERNTRACK 前向模式匹配（向量时钟预测监控）](#13-运行时监视器-i-patterntrack-前向模式匹配)
14. [运行时监视器 II：后向预测匹配（事件日志重排）](#14-运行时监视器-ii-后向预测匹配)
15. [运行时监视器 III：SPD-Online 死锁预测算法](#15-运行时监视器-iii-spd-online-死锁预测算法)
16. [运行时监视器 IV：RaceHB 数据竞争检测算法](#16-运行时监视器-iv-racehb-数据竞争检测算法)
17. [静态运行时库 librv_monitor.a](#17-静态运行时库-librv_monitora)
18. [项目级构建支持（cmake / make 包装器）](#18-项目级构建支持)
19. [构建系统与安装布局](#19-构建系统与安装布局)
20. [-frv-ikos：静态分析剪枝插桩](#20-frv-ikos静态分析剪枝插桩)
21. [测试体系](#21-测试体系)
22. [端到端示例剖析（插桩结果实证）](#22-端到端示例剖析)
23. [关键设计决策、已知陷阱与历史修复](#23-关键设计决策已知陷阱与历史修复)
24. [与其他工具的关系（-fmemsafe、JavaMOP、IKOS）](#24-与其他工具的关系)

---

## 1. 工具定位与总体目标

Concurrent-RV 是嵌入 TrustC（LLVM/Clang fork）编译器内部的**并发程序运行时验证（Runtime Verification, RV）框架**。其核心目标是：

1. **自定义性质监控**：用户用 `.mop` 规约文件声明"事件 + 时序性质"（ERE 或事件模式 pattern），编译器自动在用户程序的事件点插入监视代码，运行时检查性质是否被满足/违反。
2. **预测式（predictive）并发监控**：不同于只观察实际执行序列的朴素监控，本工具用**向量时钟（Vector Clock, VC）** 建立 happens-before（HB）偏序，允许把**逻辑上并发的（HB 无序的）事件重排**后匹配性质——从而发现"本次调度没触发、但存在可行调度会触发"的潜在并发缺陷。
3. **内置死锁预测器（SPD-Online）**：`-frv-deadlock` 一键启用，不需要任何 `.mop`。基于向量时钟 + 锁序历史，**同步保持（sync-preserving）地**预测 size-2 锁序环死锁——在程序真正挂死之前（锁请求事件发生时）报警。
4. **内置数据竞争检测器（RaceHB）**：`-frv-datarace` 一键启用，不需要任何 `.mop`。FastTrack 风格的 epoch/VC 混合算法，报告无同步冲突访问的精确源码位置。
5. 三种模式**完全解耦**、可任意组合：`clang -frv=prop.mop -frv-deadlock -frv-datarace ...` 同时做自定义性质预测监控 + 死锁预测 + 数据竞争检测。

与 TrustC 已有的 `-fmemsafe`（固定内存安全插桩）不同：`-frv` 的性质是**用户可编程的**（`.mop`），并发检测是**预测性的**（向量时钟重排），框架是**可扩展的**（新性质只需新 `.mop`）。

### 工具链总览（一句话版）

```
.c/.cpp + .mop
   │ clang -frv=… (Driver, Clang.cpp)
   ├─① cmop (Java)          .mop → .rvm + <name>MonitorAspect.ah（aspect 中间语言）
   ├─② rv-monitor (Java)     .rvm → __RVC_<Spec>_Monitor.cc/.h（含 SPD/RaceHB/PATTERNTRACK 全部机器）
   ├─③ 后处理               assert 重定位 + pthread_t tid 签名补丁
   ├─④ clang++ 编译          → libaspect.a
   ├─⑤ 加载 libConcurrentRV.so 插件（-load + -add-plugin ConcurrentRV）
   │     └─ ANTLR 解析 .ah → ASTMatcher 注册 → AST 直接变换（内存中插桩）
   └─⑥ 链接                 libaspect.a + librv_monitor.a + -lstdc++ -lpthread
```

---

## 2. 总体架构与数据流

### 2.1 组件清单（目录 ↔ 职责）

| 目录/文件 | 组件 | 语言 | 职责 |
|---|---|---|---|
| `clang/include/clang/Driver/Options.td` | 驱动选项定义 | TableGen | `-frv`、`-frv-concurrent`、`-frv-deadlock`、`-frv-datarace`、`-frv-aspect-dir`、`-frv-ikos`、`-frv-ikos-report`、`-frv-print`、`-fno-rv` |
| `clang/lib/Driver/ToolChains/Clang.cpp` | **Driver 编排层** | C++ | 单文件模式跑 cmop→rv-monitor→libaspect 管线；项目模式跳过；给 cc1 推插件参数；`-frv-ikos` 预跑 IKOS，`-frv-ikos-report` 直接转发预生成报告 |
| `clang/lib/Driver/ToolChains/Gnu.cpp` | 链接层 | C++ | 链接 `libaspect.a` + `librv_monitor.a` + `-lstdc++ -lpthread` |
| `cmop-rv/cmop/` | **cmop**（JavaMOP fork） | Java/Maven | `.mop` 解析 → `.rvm`（规约中间格式）+ `.ah`（aspect 中间语言） |
| `cmop-rv/rv-monitor/` | **rv-monitor** | Java/Maven | `.rvm` → 监视器 C++ 源码；`logicpluginshells/pattern/CPattern.java` 是核心代码生成器 |
| `antlr/` | aspect 解析器 | C++ (ANTLR4) | 插件内解析 `.ah`：grammar（.g4）+ 预生成 Lexer/Parser/Visitor + `pointcut.h` 数据模型 |
| `plugin/` | **libConcurrentRV.so** | C++ (clang 插件) | ASTMatcher 匹配 + AST 直接变换插桩。`src/cxx/` 是活代码（`src/c/` 为遗留死代码） |
| `runtime/` | **librv_monitor.a** | C/C++ | `concurrent_runtime.cc`（`__concurrent_*` 打印桩）、`pattern_runtime.c`（独立 PatternMonitor 实现，遗留） |
| `mop/crv_default.mop` | 内置默认规约 | .mop | 无用户 `.mop` 时驱动 cmop→rv-monitor 管线生成携带 SPD/RaceHB 的监视器 |
| `cmake/ConcurrentRV.cmake`、`bin/crv-scan`、`bin/crv-cc`、`bin/crv-c++`、`bin/crv-ikos-merge.py` | 项目级包装器 | CMake/Shell/Python | 共享 aspect 模式：管线只跑一次。`crv-scan` 是入口（`crv-scan --ikos make` 等）；`crv-ikos-merge.py` 是它的整程序报告合并 helper |
| `test/` | lit 测试 | C + FileCheck | 各模式端到端测试 |

### 2.2 端到端数据流（单文件模式，逐步）

以 `clang -frv=prop.mop -frv-deadlock -frv-datarace test.c -o test -lpthread` 为例：

1. **Driver 阶段**（`Clang.cpp::ConstructJob`，~L7081-7353）：
   - `EffectiveConcurrent = RVConcurrent || RVDeadlock || RVDataRace`（= true，因为后两者）。
   - 无 `-frv-aspect-dir` → 单文件模式。`MopPath = prop.mop`，`Prefix = "prop"`。
   - `findRVTool` 定位 cmop / rv-monitor：`CLANG_RV_CMOP`/`CLANG_RV_RV_MONITOR` 环境变量 → resource dir 默认路径（`<res>/cmop-rv/cmop/bin/cmop`）→ PATH。
   - 创建 `./propaspect/`（cwd 下，以 .mop 词干命名）。
   - 执行 `cmop -v -d ./propaspect prop.mop` → 生成 `prop.rvm` + `propMonitorAspect.ah`。
   - 执行 `sh -c "cd propaspect && rv-monitor -c -p prop.rvm"` → 生成 `__RVC_prop_Monitor.h/.cc`。
   - **后处理**每个 `.cc`：
     - 注入 `#include <assert.h>`（若缺）。
     - **assert 重定位**：正则收集所有 `{ assert(...); }`，把 assert 语句插入到每个 `if(loc==NULL` 守卫行**之前**——保证用户写在事件体里的 assert 在 null 检查前执行。
     - **`patchRVSignatures(Path, EffectiveConcurrent)`**：并发模式下，逐行扫描 `__RVC_*` 函数**声明/定义**（判定：行内 `__RVC_` 前有返回类型 + `)` 后紧跟 `;` 或 `{`），在参数列表最前注入 `pthread_t tid`。跳过：`_reset` 结尾、含 `update`、含 `_mutex_`、参数已以 `pthread_t` 开头的函数。
   - 执行 `sh -c "cd propaspect && clang++ -O3 -UNDEBUG -fPIC -c *.cc && ar rcs libaspect.a *.o"`。
   - `setenv("CRV_TMPDIR", "./propaspect")` 供链接阶段使用。
   - 给 cc1 推参数：
     ```
     -load <res>/libConcurrentRV.so
     -add-plugin ConcurrentRV
     -plugin-arg-ConcurrentRV -aspectpath=./propaspect/propMonitorAspect.ah
     -plugin-arg-ConcurrentRV -concurrent
     -plugin-arg-ConcurrentRV -monitorprefix=__RVC_prop_
     -plugin-arg-ConcurrentRV -deadlock        (若 -frv-deadlock)
     -plugin-arg-ConcurrentRV -datarace        (若 -frv-datarace)
     -I ./propaspect
     -include ./propaspect/__RVC_prop_Monitor.h
     ```
     -include 强制包含监视器头，使 clang 在 AST 里看到真实 `__RVC_*` 原型（带 pthread_t），避免隐式声明导致的 CodeGen 类型不匹配崩溃（CGCall.cpp:4188）。**注意**：rv-monitor 用 .mop 内的 **pattern 名**命名监视器（`bound.mop` 声明 `Array(...)` → `__RVC_Array_Monitor.h`），所以 driver 会扫描 aspect 目录取真实 `__RVC_*_Monitor.h` 文件名，词干只是回退值。
2. **编译阶段**（cc1 + 插件）：
   - 插件加载后 `CodeRefactorPluginAction::CreateASTConsumer` 建 `CXXCodeRefactorASTConsumer`。
   - ANTLR 解析 `.ah` → `Env`（aspect 数据模型）。
   - 按 aspect 的 jointpoint + 模式标志注册 ASTMatcher。
   - 每个 TopLevelDecl：`Finder.matchAST()` → 命中回调 `run()` → `CXXAstTransform` 在**内存中直接改写 AST**（不落盘，`-print` 才导出 `_instrumentation.i/.c`）。
   - 并发模式下额外：`main` 函数体开头注入 `__rvc_concurrent_init(pthread_self());` 以及（按标志）`__RVC_set_deadlock(pthread_self());` / `__RVC_set_datarace(pthread_self());`。
   - cc1 用改写后的 AST 正常 CodeGen 出对象文件。
3. **链接阶段**（`Gnu.cpp`，~L582-602）：有 `-frv*` 且无 `-frv-aspect-dir` 时：
   ```
   $CRV_TMPDIR/libaspect.a  -L $CRV_TMPDIR
   <res>/librv_monitor.a
   -lstdc++   （监视器是 C++）
   -lpthread
   ```
4. **运行阶段**：插桩调用 `__RVC_prop_lock/unlock/read/write/...` → 内部分别喂给 SPD-Online、RaceHB、PATTERNTRACK 三套机器（各自受 enable 标志门控）→ 违规时打印报告 / 执行 `.mop` 的 `@match`/`@violation` handler。

### 2.3 中间产物目录

`./<prefix>aspect/`（prefix = .mop 词干；内置探测器时 = `crv_default`）：

```
prop.rvm                    cmop 输出（规约中间格式）
propMonitorAspect.ah        cmop 输出（aspect 中间语言，插件吃这个）
__RVC_prop_Monitor.h        rv-monitor 输出（监视器头）
__RVC_prop_Monitor.cc       rv-monitor 输出（监视器实现）
__RVC_prop_Monitor.o        编译产物
libaspect.a                 打包的监视器静态库
```

---

## 3. 三种监测模式与编译器选项

### 3.1 选项语义（Options.td L1237-1248 + Clang.cpp）

| 选项 | 语义 | 是否需要 .mop | 依赖关系 |
|---|---|---|---|
| `-frv=<prop.mop>` | 自定义性质监控（JoinOrSeparate） | 是（本身即给定） | — |
| `-frv-deadlock` | 内置 SPD-Online 死锁预测 | **否** | 隐含并发模式；自动链接 pthread |
| `-frv-datarace` | 内置 RaceHB 数据竞争检测 | **否** | 隐含并发模式 |
| `-frv-concurrent` | 对自定义 .mop 做向量时钟**预测**监控（跨线程重排匹配） | 需与 `-frv=<mop>` 连用 | **不**再自动启用死锁/竞争探测器（三参数解耦重构） |
| `-frv-aspect-dir=<dir>` | 项目模式：复用预生成 aspect，跳过 per-file Java 管线 | — | 与 `-frv*` 连用 |
| `-frv-ikos` | 先跑 IKOS 缓冲区溢出静态分析（**逐 TU**），跳过被证明安全的行的插桩 | 仅对 `-frv=<mop>` 有意义（无 RV 时告警 unused） | 项目模式需 `-j1`（每 TU 重写 `<aspect>/ikos_result.json`） |
| `-frv-ikos-report=<json>` | 跳过逐 TU IKOS 调用，直接吃**预生成的整程序报告**（`crv-scan --ikos` 产出）；与 `-frv-ikos` 同时给时后者被忽略并告警 | 仅对 `-frv=<mop>` 有意义 | 与 `-frv-aspect-dir` 连用即项目模式 |
| `-frv-print` | 导出插桩后源码为源文件同目录 `<base>_instrumentation.i`（转发插件 `-print`） | 否（任一监控模式即可） | 无 RV 模式时告警 unused；调试用，深嵌套大函数可能栈溢出，默认关 |
| `-fno-rv` | 关闭（claim 用） | — | — |

关键派生逻辑（Clang.cpp）：

```cpp
bool EffectiveConcurrent = RVConcurrent || RVDeadlock || RVDataRace;
```

- 两个内置探测器**必须**走并发模式（需要 pthread_t tid 插桩和向量时钟机器），所以 `-frv-deadlock`/`-frv-datarace` 隐含 concurrent。
- 三模式独立组合；至少给一个。
- 探测器不需要 `.mop`：此时 `MopPath = <ResourceDir>/concurrent-rv/mop/crv_default.mop`（脚手架规约，见 §4.4）。

### 3.2 插件侧收到的模式参数（main.cpp ParseArgs）

`-plugin-arg-ConcurrentRV` 传入：`-aspectpath=<.ah>`、`-print`（driver `-frv-print` 转发）、`-rtems`、`-sync`、`-concurrent`、`-deadlock`、`-datarace`、`-afl`、`-monitorprefix=__RVC_<prefix>_`、`-ikos=<json>`（来自 `-frv-ikos` 的逐 TU 预跑结果，或 `-frv-ikos-report` 直接转发的整程序报告——见 §20.2）。

- `concurrentMode`：启用 conc-\* 同步/内存事件 matcher + main 注入 `__rvc_concurrent_init`。
- `deadlockMode`/`dataraceMode`：门控（a）内存访问 matcher 只在 dataraceMode 注册（死锁模式不需要、避免巨大开销）；（b）main 注入对应的 `__RVC_set_*` 使能调用。
- `monitorPrefix`：并发插桩直接生成 `__RVC_<prefix>_lock(...)` 等调用（绕过 aspect 的 args 绑定机制）；为空时回退到 `__concurrent_*`（librv_monitor.a 里的打印桩）。

---

## 4. 规约语言 .mop 语法与语义

### 4.1 结构

```mop
#include <stdio.h>                     // 透传到监视器

SpecName(parameter_type_list) {        // 参数即 parametric 绑定变量（通常 void* key）
    // 全局声明（如 std::unordered_map<...> Arraymap;）——cmop parse2 提取
    event <name> before|after(param_list) :
              <pointcut> && [args(...) | result(...)] {
        // 事件动作（可选）：内联 assert 或任意 C 语句
    }
    ere:    <事件正则序列>              // 或
    pattern: <事件序列>                 // 二选一；pattern 走 CPattern 生成器
    @match     { ... }                  // 性质满足 handler（CPattern 用）
    @violation { ...; __RESET; }        // 性质违反 handler
}
```

### 4.2 pointcut（切点）全集

| pointcut | 语义 | 插桩目标 AST 节点 |
|---|---|---|
| `call(% func(...))` | 函数调用点（% = 任意返回类型；`...` = 任意参数） | `CallExpr`（callee 名匹配） |
| `execution(% func(...))` | 函数执行体 | `FunctionDecl`（before）；after → 体内每个 `ReturnStmt` |
| `args(key)` | 提取调用实参到绑定变量 key | 与 call 组合，取 `CallExpr::getArg(i)` |
| `result(key)` | 提取调用返回值 | 与 call 组合，捕获返回值到临时变量 |
| `assign(var)` | 对变量 var 的赋值 | `BinaryOperator(=)` 的 LHS / 带初始化的 `VarDecl` |
| `derefPointer(key)` | 指针解引用 | `UnaryOperator(*)` / `MemberExpr(->)` / `ArraySubscriptExpr` |
| `endProgram()` | 程序退出 | `exit()` 调用 + `main` 的 `returnStmt` |
| `expr(...)` | C++ 构造/new/delete 表达式 | `CXXConstructExpr` / `CXXNewExpr` / `CXXDeleteExpr` |
| `ud(<matcher>)` | **用户自定义 AST matcher**（字符串即 clang dynamic matcher 表达式，如 `arraySubscriptExpr()`） | matcher 命中的任意 Stmt/Decl |
| `astpos("p:1,q:2")` | 与 ud 组合的参数寻位（见 §11.4） | — |
| `within(<scope>)` | 限定作用域（函数/命名空间） | matcher 加 `hasAncestor` 约束 |
| `holdLock(var)` | 持锁上下文 | sync 模式遗留 |

### 4.3 内置并发事件集

CPattern 把 8 个**内置事件**无条件并入事件表（即使用户 .mop 未声明，pattern 公式里可直接引用；cmop 的 `generateRVFile2`/`getMissingBuiltinEvents` 也会在 .rvm 里补空声明 `event evt(void* key){}`）：

```
lock  unlock  read  write  signal  wait  thread_create  thread_join
```

- `lock`/`unlock`：由插件硬编码的 conc-ptm/conc-mutex matcher 钩 pthread_mutex_lock/unlock、std::mutex.lock/unlock/try_lock、lock_guard/unique_lock。
- `read`/`write`：由 conc-mem-\* matcher 钩内存访问（\*p、a[i]、p->f、全局变量引用）。
- `wait`：pthread_cond_wait/timedwait、cv.wait——携带额外 mutex 参数。
- `signal`：pthread_cond_signal/broadcast、notify_one/all。
- `thread_create`/`thread_join`：pthread_create（AFTER，解引用 arg0 得子线程 tid）/ pthread_join。

### 4.4 内置默认规约 crv_default.mop（脚手架）

```mop
crv_default(void* key) {
    event lock   before(void* key) : call(% pthread_mutex_lock(...)) && args(key) {}
    event unlock after(void* key)  : call(% pthread_mutex_unlock(...)) && args(key) {}
    event write  before(void* key) : assign(key) {}
    pattern: lock unlock
    @violation { /* 故意为空：真正检测在 SPD/RaceHB */ }
}
```

存在意义：`-frv-deadlock`/`-frv-datarace` 不带 .mop 时，仍要驱动 cmop→rv-monitor 管线**生成**携带 SPD-Online + RaceHB + `__RVC_crv_default_*` 包装函数的监视器（rv-monitor 对任何 `pattern:` 规约都会生成全套并发包装与 enable 机制）；实际的事件钩取由插件**硬编码的 conc-\* matcher**完成，不依赖这个 aspect 的内容。

### 4.5 官方示例规约

- `mop/uaf.mop`（预测式 use-after-free）：`pattern: malloc free dref`——malloc(result) → free(args) → derefPointer；线程 A malloc→use→free 与线程 B 并发解引用同一指针，向量时钟证明重排 malloc→free→dref 可行即预测 UAF。
- `test/race_simple/race_simple.mop`：`pattern: unlock write`——解锁后另一并发写（数据竞争模式的性质化表达）。
- `test/assert_demo/NullCheck.mop`：`ere: allocResult endProg`，事件体内联 `assert(key != NULL)`。
- `test/IKOStest/bound.mop`：`ud(...)` + `astpos` 的数组越界检查（见 §11.4）。

---

## 5. Driver 层设计

### 5.1 辅助函数（Clang.cpp L4453-4557）

```cpp
static std::string findRVTool(const char *EnvVar, const char *Name,
                              const std::string &ResourceDefault = "");
// 优先级：环境变量 → resource dir 默认路径 → PATH (findProgramByName)

static int runRVCommand(const std::vector<std::string> &Args);
// llvm::sys::ExecuteAndWait 同步执行，返回退出码

static void patchRVSignatures(const std::string &Path, bool Concurrent);
// 并发模式签名补丁：给 __RVC_* 声明/定义注入 pthread_t tid 首参
// 跳过规则：FName.endswith("_reset") || contains("update")
//        || contains("_mutex_") || Params.startswith("pthread_t")
```

patchRVSignatures 的行级判定（避免误改调用点）：
1. 行内含 `__RVC_`；
2. `__RVC_` 之前有非空白（返回类型 → 是声明/定义）；
3. `(...)` 之后紧跟 `;` 或 `{`。

### 5.2 单文件模式管线（Clang.cpp L7105-7262）

见 §2.2 步骤 1。补充细节：

- **assert 重定位**（从旧 wac1 工具的 buildAspect 移植，改为 C++ std::regex 自包含实现）：
  - 收集正则 `\{\s*(assert\s*\([^;]+\);)\s*\}` 的所有匹配；
  - 对每个匹配 `if\s*\(\s*loc\s*==\s*NULL` 的行，把收集到的 assert 按原缩进插到该行之前。
  - 动机：rv-monitor 生成的事件包装函数里，用户事件动作被放在 `if (loc == NULL) ...` 守卫之后；assert 必须在守卫前执行。
- `concurrent_runtime.cc` 不参与 assert 重定位（特判文件名后缀跳过）。

### 5.3 项目模式（-frv-aspect-dir）

- `AspectDir` 从选项取（容忍前导 `=`）。
- `TmpDir = AspectDir`，**跳过整个 Java 管线**，也**不 setenv CRV_TMPDIR**（cmake 模块负责链接，避免双链接）。
- 其余（插件参数、-include）与单文件模式一致。

### 5.4 链接（Gnu.cpp L582-602）

条件：有 `-frv`/`-frv-deadlock`/`-frv-datarace` 且**无** `-frv-aspect-dir`：

```cpp
if (const char *Tmp = getenv("CRV_TMPDIR")) {
  CmdArgs.push_back(Tmp + "/libaspect.a");
  CmdArgs.push_back("-L"); CmdArgs.push_back(Tmp);
}
CmdArgs.push_back(ResourceDir + "/librv_monitor.a");
CmdArgs.push_back("-lstdc++");   // 生成的监视器是 C++
CmdArgs.push_back("-lpthread");
```

---

## 6. Java 工具链：cmop（JavaMOP fork）

入口 `javamop/JavaMOPMain.processSpecFile`：

```java
MOPSpecFile spec = SpecExtractor.parse(file);          // .mop → AST
String GlobalDeclarations = SpecExtractor.parse2(file); // spec 体前的全局声明
writeFile(processor.generateRVFile2(spec, GlobalDeclarations), location, ".rvm", null);
writeFile(processor.generateAJFile(spec), location, "MonitorAspect.ah", aspectname);
```

### 6.1 generateRVFile2（MOPProcessor.java）

把 MOPSpecFile 序列化回 `.rvm` 文本（tab 缩进规范化），并做两件关键事：

1. **补内置事件**：`getMissingBuiltinEvents` 扫 pattern 公式的 token，若引用了 8 个内置事件之一而用户未声明，在 spec 花括号后插入 `event <evt>(void* key){}`。
2. **注入全局声明**：`parse2` 抓到的 `Array(int idx,int len,void* key){ std::unordered_map<...> ...;` 之类在花括号开头插入（供 parametric 监视器维护 per-key 状态）。

### 6.2 generateAJFile → AspectCCode → CombinedAspect（.ah 生成）

`AspectCCode.toString()` = `CombinedAspect.toString()`。生成规则（CombinedAspect.java）：

```
aspect <SpecName>{
    advice <pointcut> : <before|after>(<param_list>){
        __RVC_<SpecName>_<event>();
    }
    ...
};
```

- 对每个用户事件：把 `.mop` 的 pointcut 字符串做**括号配平解析**（内部 Stack 类匹配 `(`...`)`），规范化成 .ah 的 pointcut 语法：
  - `call(...)`/`execution(...)`/`expr(...)` → 字符串加引号：`call("% pthread_mutex_lock(...)")`；
  - `derefPointer(X)` → `deref("X")`；`assign(X)` → `assign("X")`；`ud(X)` → `ud("X")`；
  - `endProgram()` 原样；
  - `condition(...)` 子句被**剥离**（找到平衡括号后 replace 成空格）；结尾悬空 `&&` 截断；
  - `&&` 组合的 and 子句重排（`sortAndPointCuts`：含参数名的排前），`within`/`holdLock` 特殊格式化。
- advice 体只放一个**无参调用** `__RVC_<Spec>_<event>();`——实参（key、tid、loc）由**插件在 AST 变换时按监视器函数原型注入**（见 §10.3）。
- **内置事件的 .ah advice**：`generateBuiltinEventAdvice` 只为 pattern 公式引用且未声明的 `write` 生成 `assign("key") : before(void* key)`；`lock/unlock/wait/signal` 等由并发模式 matcher 自动处理，**不**生成 .ah advice（BUILTIN_POINTCUTS 表只有 write 一行，注释明确说明该设计）。

---

## 7. Java 工具链：rv-monitor 与 CPattern 代码生成器

### 7.1 rv-monitor 主流程（`c/rvc/Main.java`）

```
rv-monitor -c [-p] <spec>.rvm
  parseInput(.rvm) → CSpecification        （事件表/参数/handlers/formalism/formula/声明）
  sendToLogicRepository(spec, pluginsDir)  （XML → LogicPluginFactory 按 formalism 分发）
  evaluateLogicPluginShell:
      "fsm"    → CFSM / CFSMrtems
      "tfsm"   → CTFSM
      "cfg"    → CPPCFG
      "pattern"→ CPattern     ← 本工具的核心
  outputCode:
      写 __RVC_<Spec>_Monitor.h：#include 列表 + extern "C" { properties["header declarations"] }
      写 __RVC_<Spec>_Monitor.cc：#include 头 + properties["state declaration"]
                                 + declarations + categories + reset
                                 + monitoring body + event functions
```

`-p` = parametric（driver 两种模式都传）。生成的 `.cc` 是 **C++ 源**（CPattern 生成 STL 容器代码），编译进 libaspect.a。

### 7.2 CPattern.java 总体（`logicpluginshells/pattern/CPattern.java`，1489 行）

职责：给定 `pattern:` 公式（事件名序列）+ 事件表，**生成一个完整的 C++ 监视器源文件**，内含四套独立机器：

1. **PATTERNTRACK**：向量时钟预测式模式匹配（前向候选 + 后向重排，见 §13/§14）；
2. **SPD-Online**：死锁预测（见 §15）；
3. **RaceHB**：数据竞争检测（见 §16）;
4. **事件包装层** `__RVC_<spec>_<event>(pthread_t, void*, char*)`：把每个事件分发到上面三套机器 + 执行 .mop 里的事件动作。

#### 7.2.1 事件表与 VC 类别

```java
String[] builtinEvents = {"lock","unlock","read","write","signal","wait","thread_create","thread_join"};
// LinkedHashSet 并入用户事件 → fullEvents（enum RVC_EVENT_<NAME> = 下标）

vcCategory: lock→"lock"(1)  unlock→"unlock"(2)  read→"read"(3)  write→"write"(4)
            signal→"unlock"(2, release 语义)   wait→"lock"(1, acquire 语义)
            thread_create/join→"generic"(0)
// 生成查表数组 __rvc_event_vc_category[]
```

VC 类别决定事件如何更新向量时钟（PATTERNTRACK 用，见 §13.2）：
- **1 lock（acquire 类）**：先 merge 锁的 VC（获得上一个 unlock 的 HB 信息），自增，不发布；
- **2 unlock（release 类）**：不自增前 merge，自增后把线程 VC **拷贝**到锁 VC（下一个 lock 能看见）；
- **3 read**：先 merge 变量写 VC（reads-from 依赖），自增，不发布；
- **4 write**：**不**预 merge（写-写天然并发），自增后把 VC 发布到变量 VC；
- **0 generic**：只自增线程自身时钟。

#### 7.2.2 生成的状态声明（state declaration 属性）

- 头文件：`<atomic> <deque> <tuple> <set> <map> <unordered_map> <vector> <mutex> <thread> <algorithm> <iostream> <utility> <cstdint> <string>`（SPD/RaceHB 所需）。
- 常量：`RVC_MAX_THREADS=64`、`RVC_PATTERN_LEN=<n>`、`RVC_MAX_CANDIDATES=64`、`RVC_MAX_ADDR_SLOTS=256`、`RVC_MAX_EVENTS=1024`。
- PATTERNTRACK：`RVC_VectorClock{int clocks[64]}`、`RVC_Candidate{matched_pos, matched_vcs[], matched_addrs[], matched_types[], matched_locs[]}`、`RVC_EventLogEntry{event_type, addr, vc, loc}`、全局 `RVC_PatternMonitor __rvc_pattern_monitor`（含 thread_vcs、candidates、lock/var VC 槽、event_log[1024]、created_thread_vcs 等）。
- SPD-Online 数据结构（见 §15.1）。
- RaceHB 数据结构（见 §16.1）。
- 全局互斥：`g_spd_tid_mtx`/`g_spd_mtx`；`g_tid_mtx`/`g_ts_map_mtx`/`g_var_mtx`/`g_lock_mtx`/`g_report_mtx`。
- **使能标志**：

```cpp
extern "C" int __crv_enable_deadlock  = 0;
extern "C" int __crv_enable_datarace = 0;
extern "C" void __RVC_set_deadlock(pthread_t tid) { (void)tid; __crv_enable_deadlock = 1; }
extern "C" void __RVC_set_datarace(pthread_t tid){ (void)tid; __crv_enable_datarace = 1; }
```

每个 SPD/RaceHB handler 首行 `if (!__crv_enable_*) return;` —— 探测器默认休眠，由插件按 `-frv-deadlock`/`-frv-datarace` 注入的 setter 调用打开（见 §12）。

#### 7.2.3 生成的头声明（header declarations 属性）

```c
void  __rvc_pattern_init(void);
int   __rvc_pattern_get_thread_index(pthread_t tid);
void  __rvc_pattern_event(int event_type, void* addr, char* loc);
void  __rvc_pattern_wait_event(int event_type, void* addr, void* mutex_addr, char* loc);
void  __rvc_pattern_report(void);
void  __rvc_concurrent_init(pthread_t tid);
void  __RVC_<spec>_<event>(pthread_t tid, void* addr, char* loc);      // 每个事件
void  __RVC_<spec>_wait(pthread_t tid, void* addr, void* mutex_addr, char* loc);  // wait 特殊
void  __RVC_<spec>_acquire(pthread_t tid, void* addr, char* loc);      // acquire 回调
```

#### 7.2.4 事件包装函数的分发逻辑（event functions 属性）

对每个事件名生成（`__RVC_<spec>_<event>`）：

- **wait**（特殊签名含 mutex_addr）：执行 .mop 事件动作 → `__rvc_pattern_wait_event(...)`。
- **thread_create**：先在 PATTERNTRACK 里建立 parent→child HB 边（parent VC 自增，快照存入 `created_thread_ids/vcs`，子线程首次注册时继承，见 §13.1），再 `__RVC_SPD_create(tid, addr)` + `__RVC_RaceHB_create(tid, addr)`。
- **thread_join**：PATTERNTRACK 建立 child→parent HB 边（merge child VC 到 parent），再 SPD/RaceHB join。
- **lock**：`__RVC_SPD_lock(tid, addr, loc)`（RaceHB 的 lock 在 acquire 回调里做）。
- **unlock**：`__RVC_SPD_unlock` + `__RVC_RaceHB_unlock`。
- **read/write**：`__RVC_SPD_read/write` + `__RVC_RaceHB_read/write`。
- 每个包装末尾统一：执行 .mop 里该事件的**动作代码**（`cSpec.getEvents().get(evt).getAction()`，即事件体里内联的 assert 等）→ `__rvc_pattern_event(RVC_EVENT_<EVT>, addr, loc)`。
- **acquire 回调**（`__RVC_<spec>_acquire`）：体 = `__RVC_RaceHB_lock(tid, addr);`——插桩在锁成功获取**之后**调用，与锁前调用的 lock 事件参数一致。

#### 7.2.5 @match handler 注入

CPattern 从 `cSpec.getHandlers().get("match")` 取 .mop 的 `@match` 代码，`__RESET` 替换为 `__RVC_<spec>reset()`，逐行缩进后内嵌进 `__rvc_pattern_report()`（前向）与 `__rvc_backward_fill` 完成分支（后向）——模式匹配成功时打印各事件 loc 后执行用户 handler。

#### 7.2.6 逻辑仓库（logicrepository）

formalism（ere/ltl/fsm/...）先经 `plugins_logicrepository/<logic>/` 下的逻辑插件处理（如 ere→有限自动机）；`pattern` 逻辑对应的插件在 `plugins_logicrepository/pattern/`。rv-monitor 按 `logicOutputXML.getProperty().getLogic()` 字符串选择 shell。

---

## 8. Aspect 中间语言（.ah）与 ANTLR 解析器

### 8.1 .ah 语法（antlr/aspectLexer.g4 + aspectParser.g4）

```
start      : element* EOF
element    : header | aspect
header     : HASH INCLUDE HEADER_STRING_Q|T          // #include "x.h" / <x.h>
aspect     : ASPECT ID aspect_block
aspect_block: LB (filter | declaration)* RB SEMICOLON
declaration: ADVICE pointcuts COLON advice code_block  // advice <pc> : before(void* key){ code }
filter     : FILTER LP filter_expr RP                 // FILTER may_reach(call("..."), key)
filter_expr: filter_and (OR filter_and)*               // && 内层、|| 外层
advice     : advice_type LP param_list? RP             // before/after/around
pointcuts  : or_pointcuts (AND or_pointcuts)*          // && 优先于 ||
or_pointcuts: unary_pointcut (OR unary_pointcut)*
unary_pointcut: (NOT)? base_pointcut
base_pointcut:
    CALL LP STRING RP            // call("% f(...)")
  | EXPR LP STRING RP            // expr(...)
  | EXECUTION LP STRING RP
  | ARGS LP id_list RP           // args(a, b)
  | RESULT LP ID RP
  | ASTPOS LP STRING RP          // astpos("len:2,key:1")
  | TARGET LP ID RP
  | WITHIN LP STRING RP
  | DEREF LP STRING RP           // deref("int*")
  | END_PROGRAM LP RP
  | HOLDLOCK LP ID RP
  | ASSIGN LP STRING RP          // assign("x")
  | UD LP STRING RP              // ud("arraySubscriptExpr()")
```

ANTLR4 C++ runtime 完整 vendored 在 `antlr/thirdparty/antlr4-runtime/`；Lexer/Parser/Visitor 预生成于 `antlr/generated/`（维护者可用 `ANTLR_REGENERATE=ON` + antlr-4.9.3-complete.jar 重生成）。编成静态库 `crv_antlr`，链进插件。

### 8.2 数据模型（antlr/include/pointcut.h，893 行）

| 类 | 字段/要点 |
|---|---|
| `PointcutType` 枚举 | `CALL EXECUTION ARGS RESULT DEREF END_PROGRAM WITHIN TARGET EXPR HOLDLOCK COMPOUND COMP_AND COMP_OR COMP_NOT UNKNOWN_PC ASSIGN UD ASTPOS` |
| `AdviceType` | `BEFORE AFTER AROUND` |
| `ParamType` | `VOID INT FLOAT DOUBLE CHAR SHORT ANY(%) UNKNOW_PA` |
| `VarType` | paramString（`string`→`basic_string<char>` 替换）、isPtr、pointer 后缀 |
| `Param` | VarType + varName |
| `Advice` | adviceType + paramList；`getCorreParam(name)` 按名找参 |
| `Func` | 从函数签名字符串解析：返回类型、`declScope`（`A::`）、`ownerType`（`a.b` 的 a）、`new`/`delete` 关键字、`operator` 运算符、参数列表（`<...>` 深度配平的逗号切分；`...` → `%`） |
| `BasePointcut` | pointcutType + funcString + identifierList + varname/udkey + isNot；WITHIN 拆 nameSpace/funcSpace |
| `OrPointcut`/`AndPointcut` | basepointcut 的 OR 列表 / OrPointcut 的 AND 列表；`getWithin()` 提取 within 约束 |
| `FilterAtom`/`FilterExpr` | `may_reach/may_have/must_reach/must_have(call("..."), key)` 原子 + AND/OR 平铺序列（ERE 剪枝用） |
| `JointPoint` | code（advice 体文本）+ pointcut + advice + filter；`getCallRVCName()` 从 code 提取被调函数名 |
| `Aspect` | className + jointPoint 列表 |
| `Env` | headers + aspect + fileName + varIndex（`getVarIndex()` 产生 `_1/_2` 后缀保证临时变量唯一）；**`getJpForBind(bindString)`**：按 `<funcName>-<pointcut>-<adviceType>-<code>` bind 串反查 JointPoint（assign-stmt/decl-init、`__RVC` code 尾段特判）；`getJpforUDkey(udkey)` |

### 8.3 解析入口（antlr/src/antlr.cpp + aspectVistor.cpp）

```cpp
Env getInfoFromPath(string fileName) {
    ANTLRInputStream input(stream); aspectLexer lexer(&input);
    CommonTokenStream tokens(&lexer); aspectParser parser(&tokens);
    aspectVisitor visitor;
    return visitor.visitStart(parser.start(), fileName).as<Env>();
}
```

Visitor 递归构建 AndPointcut/OrPointcut/BasePointcut 树；`visitAspect` 里 **FILTER 绑定到其后的下一个 declaration**（pendingFilter 机制）；`visitUnaryPointcut` 的 UD 分支对 `\"` 做 regex 反转义（grammar STRING 里的转义引号）。

---

## 9. 插桩插件 libConcurrentRV.so：ASTMatcher 匹配层

### 9.1 插件注册与入口（plugin/src/main.cpp）

```cpp
class CodeRefactorPluginAction : public PluginASTAction {
    CreateASTConsumer → CXXCodeRefactorASTConsumer(aspectPath, file, CI, printSource,
        syncModel, afl, result, isrtems, concurrentMode, monitorPrefix,
        deadlockMode, dataraceMode, ikosResultPath);
    getActionType() → AddBeforeMainAction;   // 在主编译动作前跑
    ParseArgs: -aspectpath= / -print / -rtems / -sync / -concurrent / -deadlock
               / -datarace / -afl / -monitorprefix= / -ikos= / -help / -v
};
static FrontendPluginRegistry::Add<CodeRefactorPluginAction> X("ConcurrentRV", "…");
```

（`plugin/src/c/` 下的 C 版 consumer 是遗留死代码，所有工作在 `src/cxx/`。）

### 9.2 Consumer：构造时注册全部 matcher（CXXCodeRefactorASTConsumer.cpp）

构造流程：
1. `exEnv = getInfoFromPath(aspectPath)` 解析 .ah；
2. `CodeRefactorHandler.setEnv(exEnv)`（内部推 `rvcheaderPath = <aspect目录>/__RVC_<Aspect类名>_Monitor.h`）；
3. 注册 matcher，每个绑定一个 **bind 字符串** push 进 `bindList`。

**固定 matcher**（与 aspect 无关）：

| bind 串 | matcher | 条件 |
|---|---|---|
| `main-Func` | `functionDecl(isExpansionInMainFile(), hasName("main"))` | 总是 |

**syncModel matcher**（-sync 遗留互斥模型）：`mutex-LK`（cxxMemberCallExpr lock/unlock/try_lock）、`mutex-Guard-Unique`（varDecl of lock_guard/unique_lock）、`wait-LK`（cv.wait）、`pthread-mutex`（pthread_mutex_lock/unlock/trylock 调用）。

**concurrentMode matcher**（三模式核心）：

| bind 串 | matcher | 钩取目标 |
|---|---|---|
| `conc-mutex` | cxxMemberCallExpr(lock/unlock/try_lock) | std::mutex 系 |
| `conc-guard` | varDecl(lock_guard/unique_lock) | RAII 加锁 |
| `conc-cond-cv` | cxxMemberCallExpr(wait/notify_one/notify_all) | condition_variable |
| `conc-ptm` | callExpr(pthread_mutex_lock/unlock/trylock) | pthread 互斥 |
| `conc-ptc` | callExpr(pthread_cond_signal/broadcast/wait/timedwait) | pthread 条件变量 |
| `conc-ptt` | callExpr(pthread_create/pthread_join) | 线程创建/汇合 |
| `conc-mem-deref` | unaryOperator(\*, operand isAnyPointer) | `*p` |
| `conc-mem-array` | arraySubscriptExpr(base isAnyPointer) | `a[i]` |
| `conc-mem-arrow` | memberExpr(isArrow) | `p->f` |
| `conc-mem-var` | declRefExpr(to(varDecl(unless(parmVarDecl()), hasGlobalStorage()))) | 全局/静态变量引用 |

**内存访问 matcher 只在 `dataraceMode` 时注册**（死锁模式不需要，跳过以避免每次 load/store 的巨大开销）——这是三参数解耦设计的直接体现。

**aspect jointpoint matcher**（遍历 `exEnv.getAspect().getJointPoint()`，每个 basePointcut 按 PointcutType 生成）：

| pointcut | 生成的 matcher（bind 名模式） |
|---|---|
| UD | `dynamic::Parser::parseMatcherExpression(<用户 matcher 串> + ".bind(\"udkeyN\")")` → `addDynamicMatcher`；`udkeyfunc` 映射 udkeyN→funcString |
| ASSIGN | `binaryOperator(hasOperatorName("="), hasLHS(declRefExpr(to(varDecl(hasName(name)))))).bind(name+"-assign-stmt-...")` + `varDecl(hasName(name), hasInitializer(anything())).bind(name+"-decl-init-...")` |
| CALL | `callExpr(isExpansionInMainFile(), callee(functionDecl(hasName(f))))` → `<f>-call-<advice>-<code>`；within 时加 `hasAncestor(funcScopeMatcher/nameSpaceScopeMatcher)` |
| EXECUTION(before) | `functionDecl(hasName(f))` → `<f>-execution-...` |
| EXECUTION(after) | `returnStmt(hasAncestor(functionDecl(hasName(f))))` → `<f>-execution-rtstmt-...` |
| operator | `cxxOperatorCallExpr(hasOverloadedOperatorName(op))` → `<f>-operator-...` |
| EXPR | `cxxNewExpr` / `cxxDeleteExpr` / `cxxConstructExpr(hasDeclaration(cxxConstructorDecl(hasName(f))))` → `[new|delete]<f>-expr-...` |
| DEREF | 三个：unaryOperator(\*)、memberExpr(isArrow, base isAnyPointer)、arraySubscriptExpr(base isAnyPointer) → `unary-deref-<advice>` 等 |
| END_PROGRAM | `callExpr(callee(hasName("exit")))` → `exit-endProgram-...`；`returnStmt(forFunction(hasName("main")))` → `calRt-endProgram-...` |
| WITHIN | 不单独建 matcher，改造其它 matcher 的 hasAncestor 上下文 |

**afl 模式**：`exit-dump-before` / `calRt-dump-before`（exit 前 RVC_dump）。

### 9.3 HandleTopLevelDecl 驱动模型

```cpp
bool HandleTopLevelDecl(DeclGroupRef DG) {
    for (auto decl : DG) {
        if (系统头 || TemplateDecl) continue;
        Ctx->setTraversalScope({decl});            // 只遍历当前声明子树（性能）
        if (!initialized) { initializeTransForm(); importFunc(decl); Finder.matchAST(*Ctx); }
        else { if(!imported) importFunc(decl); traverseDecl(); Finder.matchAST(*Ctx); }
    }
}
```

`importFunc`：从（被 -include 强制包含的）监视器头里收集名字含 `__RV`/`RV` 的 FunctionDecl 进 `astTransform->importFunctions`（后续 `getImportFunction(name)` 直接命中，取到**真实的带 pthread_t 原型**）；还识别 `__RVC` 开头的 CXXRecordDecl（sync 模式的 `__RVC_mutex` 类）。

`HandleTranslationUnit`：置 `processEnd` + `onEndOfTranslationUnit()`（仅 -print/-rtems 时落盘输出）。

### 9.4 run()：匹配回调分发（CXXCodeRefactorMatcher.cpp）

`run(MatchResult)` 遍历 `bindList`，对每个 bind 串 `getJpForBind` 反查 JointPoint，按串内容 find 分发：

| bind 串特征 | 处理函数 | 前置过滤 |
|---|---|---|
| `assign-stmt` | handleAssignStmt | — |
| `decl-init` | handleAssignDecl | — |
| `execution-rtstmt` | handleReturnStmt | isInTemplate |
| `execution`(非 after) | handleFuncDecl | FunctionTemplateDecl 父节点跳过 |
| `call` | handleCallExpr | isInTemplate + `checkFunc`（函数名/返回类型/参数匹配，`%` 通配） |
| `operator` | handleOperatorCallExpr | isInTemplate + checkOpScope（CXXMethodDecl 的类作用域） |
| `expr` | handleCXXExpr | construct→checkConsturctExpr；new/delete→checkNewDelete |
| `unary-deref` | handleDeclRefExpr | 模板/循环头/未求值上下文/checkFilter/`checkTypeInDeref` 类型过滤 |
| `member-deref` | handleMemberExpr | 同上 + 函数成员跳过 + NOUR_Unevaluated |
| `array-deref` | handleArrayExpr | 同上 + **isIkosSafeLine 跳过** |
| `exit-endProgram`/`originRt`/`calRt` | handleCallExpr/handleReturnStmt | — |
| mutex 系（sync） | handleMutexCallExpr 等 | std::mutex 作用域检查 |
| `conc-*` | handleConc\*（见 §11） | 各自防重/防未求值 |
| `main-Func` | handleMain | — |
| dump 系（afl） | handleDumpExit/handleDumpRt | — |
| `udkeyN`（循环尾部统一处理） | handleUDStmt/handleUDDecl | ArraySubscriptExpr + isIkosSafeLine 跳过 |

`SeenNodes`（SmallPtrSet）对 deref/array/conc-mem 系列去重，防止同一节点重复插桩。

**checkFilter（ERE FILTER 剪枝）**：aspect 里 `FILTER may_reach(call("delete"), p)` 之类的表达式，目前实现了 `may_reach` 针对 delete 的保守版：向上找 enclosing FunctionDecl body，收集所有 CXXDeleteExpr 的目标变量名（`collectDeleteVars`，取不到名则记 `"*"`）；若函数内无 delete → 过滤失败跳过插桩；有且与解引用变量同名（或存在 `"*"`）→ 插桩。打印 `[FILTER] Skipping instrumentation at ...`。`must_reach` 暂按 may 处理，`may_have/must_have` 未实现。

### 9.5 关键上下文守卫（防 CodeGen 崩溃）

- `isInTemplate(Stmt)`：沿 parent 上溯遇 TemplateDecl/ClassTemplateSpecializationDecl/constexpr 函数/类模板方法 → true，跳过。
- `isInLoopHeader(Stmt)`：在 for 的 init/cond/inc 或 while/do 的 cond 里（非 body）→ true。插 deref after-advice 会把临时 DeclStmt 挪出循环边界，CodeGen 崩（CGExpr.cpp:2894）。
- `isInUnevaluatedContext(Stmt)`：在 sizeof/alignof/_Alignof 的操作数里 → true。未求值 DeclRefExpr 被提升为求值位置触发 "should not emit an unevaluated operand"（CGExpr.cpp:2771）。
- `NOUR_Unevaluated` 检查：DeclRefExpr/MemberExpr 自身或其 base 带该标记 → 跳过（EmitDeclRefLValue 断言）。
- `isInTemplate` 里还有 parent-map 环检测（AST 改写后 getParents 可能自引用死循环）。

---

## 10. 插桩插件：CXXAstTransform AST 变换层

`plugin/src/cxx/CXXAstTransForm.cpp`（6277 行）+ `include/cxx/CXXAstTransform.h`。类继承 `TreeTransform<CXXAstTransform>`（LLVM15 用 `TreeTransform-15.h`，通过宏适配 11/15 的 API 差异：`CompoundStmt_Create`、`ImplicitCastExpr_Create`、`CallExpr_Create`、`RVALUE=VK_PRValue`）。

### 10.1 AST 变换的总体策略：内存中直接改写

不走 Rewriter 文本替换，而是**直接构造新 AST 节点、替换旧 CompoundStmt**，让 cc1 后续 CodeGen 用改写后的 AST。好处：无文本坐标问题；坏处：必须手工维护类型/转换/parent-map（大量 ImplicitCastExpr 手工补），是本工具复杂度的主要来源。

核心三件套：

```cpp
// 1) 重建复合语句：把 declStmts/binaryOperators/callExpr 插到 matchSt 前或后
CompoundStmt *InsertToBody(Stmt *oldBody, const vector<DeclStmt*>&,
                           const vector<BinaryOperator*>&, CallExpr *callExpr,
                           Stmt *matchSt, AdviceType, bool insertOriginSt,
                           bool forceInsertAfter, bool forceInsertBefore);
//    sync 模式还在前后包 __RVC_update 互斥调用。

// 2) 前后都要插的变体（lock 前 + acquire 后）
CompoundStmt *InsertMutexCallToBody(oldBody, callExprBefore, callExprAfter,
                                    declStmt, matchSt, rvcStmt);

// 3) 把新 CompoundStmt 接回语法树
bool setCompoundStmt(Stmt *sourceStmt, Stmt *targetStmt, CompoundStmt *newCompound);
//    target 是 CompoundStmt → replaceCompoundStmt（找父节点：FunctionDecl.setBody /
//    If.setThen/setElse / While/For/Do/CXXForRange.setBody / Case/Default/Label.setSubStmt）
//    否则按 target 类型直接挂；最后 asContext.updateParentMap(newCompound, ...) 维护父映射
```

`AspectMapContext asContext`（util/AspectMapContext.h）是对 ASTContext parent-map 的封装，提供 `getParents()` 与 `updateParentMap()`——AST 改完后必须手动更新，否则后续 matcher/守卫走旧父链出错。

### 10.2 事件实参捕获（args/result）——TransformCallExpr 的典型流程

对 `call(% f(...)) && args(key)`：

```
t = f(a);            ⇒    void* key_1;            // DeclStmt（临时）
                          key_1 = a;              // BinaryOperator（捕获值）
                          __RVC_<spec>_<evt>(pthread_self(), key_1, "file:line:col");
                          t = f(a);               // 原语句
```

- 临时变量名 = 绑定名 + `env.getVarIndex()`（`_1`,`_2`,... 全局递增防冲突）。
- 指针类型：先声明后赋值（DeclStmt 无初始化 + BinaryOperator）；非指针：DeclStmt 带初始化。
- **result(key)**：捕获返回值。向上走 ImplicitCast/Paren/Conditional/CXXConstruct 等包装找到真正的父语句/声明，分情况：
  - `return f();` → `void* key_1 = f(); ... return key_1;`（改写 ReturnStmt 的 retValue）；
  - `x = f();` → after 建议：`x = f(); void* key_1 = x; __RVC_...;`（before 变体对称）；
  - `*p = f()`（UnaryOperator 父）→ 改写子表达式为临时变量引用。
  - **陷阱**（已修）：RESULT 提取的表达式作为另一调用实参时隐式 cast 丢失 → 需按原 arg 类型重新包 BitCast（见 §23）。
- `CreateDeclStmt/createBinaryOperator`：类型不一致时自动包 `UO_AddrOf`（lhs 是 rhs 的指针）、`UO_Deref`（反向）或 `CK_BitCast`。

### 10.3 CreateCallExpr：监视器调用的构造与 tid 注入（关键）

```cpp
CallExpr *CreateCallExpr(const vector<DeclStmt*>& declStmts, FunctionDecl *funcDecl,
                         const vector<Expr*> additionExprs, Stmt *st, Decl *ogDecl);
```

1. **tid 注入规则**（设计要点）：若 `funcDecl` 名以 `__RVC_` 开头且非 `_reset/update/_mutex_`，且**首参类型是 pthread_t**（CPattern 生成的包装恒为 `(pthread_t tid, void* addr, char* loc)`，即使非并发模式；ere/fsm 等 shell 生成的是 `(void* key, char* loc)` 无 tid）→ 首实参注入 `pthread_self()` 调用。**判定键是参数类型而不是 concurrentMode**——否则非并发 pattern mop 会缺 tid 而 CodeGen 崩（CGCall.cpp:4188 "type mismatch in call argument"）。
2. 参数匹配：按 funcDecl 形参逐个从 declStmts 取 DeclRefExpr，包 `CK_LValueToRValue`，类型不同再包 `CK_BitCast`；引用类型直通。
3. **loc 参数**：形参名含 `loc` 时，用 `st->getBeginLoc().printToString(SourceManager)`（形如 `test.c:19:5`）构造 `StringLiteral`（常量数组类型）→ `CK_ArrayToPointerDecay` → `CK_BitCast` 到 `char*`。

### 10.4 函数声明获取：getOrCreateFuncDecl

查找顺序：`importFunctions`（监视器头导入的真实原型）→ 主 AST `functionDecl(hasName)` 匹配 → **都不在则按 advice 参数类型合成 extern 前置声明**（`getQualType(VarType)` 映射 void/int/float/... /指针）。

### 10.5 并发模式的专用构造器（getOrCreateConcurrent\*FuncDecl 系）

插件为并发插桩合成/查找这些 extern 声明（找不到就造）：

| 函数 | 合成签名 | 备注 |
|---|---|---|
| `__rvc_concurrent_init` | `void (pthread_t)` | **放进 `extern "C"` LinkageSpecDecl**——若默认 C++ 链接，调用点会被 mangle 而监视器 .cc 里是 extern "C"，链接 undefined reference |
| `__RVC_set_deadlock` / `__RVC_set_datarace` | `void (pthread_t)` | 同上；**必须收 pthread_t**（patchRVSignatures 会跳过首参 pthread_t 的函数，否则被二次改签名） |
| `__concurrent_*` / `__RVC_<prefix>_{lock,unlock,signal,read,write}` | `void (pthread_t, void*, char*)` | |
| `__concurrent_wait` / `__RVC_<prefix>_wait` | `void (pthread_t, void*, void*, char*)` | condvar + mutex |
| `__concurrent_thread_{create,join}` / `__RVC_<prefix>_thread_*` | `void (pthread_t, pthread_t, char*)` | parent tid + child tid |

`CreatePthreadSelfCall()`：在 TU（含 LinkageSpecDecl 一层）里找 `pthread_self` 声明；找不到则合成 extern "C" 声明——**必须拿 C 链接的声明**，否则调用点 mangle 成 `_Z12pthread_selfv` 链接失败。

pthread_t 类型的获取：优先在 TU 里找 `pthread_t` 的 TypedefDecl，回退 `UnsignedLongTy`。

### 10.6 源位置字符串

所有并发事件调用都带 `loc` 实参：`E->getBeginLoc().printToString(SM)` → StringLiteral → decay → bitcast，同 §10.3-(3)。

---

## 11. 并发事件插桩细节

### 11.1 同步操作（TransformConcurrentSync）

op 归一（`getConcurrentOpName`）：

```
lock/try_lock/pthread_mutex_lock → "lock"
unlock/pthread_mutex_unlock      → "unlock"
wait/pthread_cond_wait/timedwait/cv.wait → "wait"
notify_one/all/pthread_cond_signal/broadcast → "signal"
```

流程：
1. 找 CompoundParent + ParentStmt（失败即返回）。
2. **取锁对象地址**：
   - CXXMemberCallExpr（`mtx.lock()`）：`getTargetExpr`（implicit object argument）→ 包 `UO_AddrOf`；
   - pthread 调用：`E->getArg(0)`（若本身是 `&m`，剥掉重包，规范化）。
3. 映射函数名：`monitorPrefix.empty() ? "__concurrent_lock" : "__RVC_<prefix>lock"`（prefix = `__RVC_<spec>_`）等。
4. wait 特殊：额外取 arg1（mutex 指针）→ `CreateConcurrentWaitCallExpr(funcName, condvar, mutex, E)`（4 参签名）。
5. 其它：`CK_BitCast` 到 `void*` → `CreateConcurrentCallExpr`。
6. **lock 双插桩**：`__concurrent_lock/__RVC_..._lock` 在**锁调用前**、`acquire` 回调在**锁调用后**（`InsertMutexCallToBody`）——acquire 里做 RaceHB 的 lock-VC merge（时序正确：只有真拿到锁才 merge）。
7. signal/unlock/wait 单侧 before 插入。

### 11.2 线程创建/汇合（TransformConcurrentThread）

- `pthread_create(&tid, ...)` → **AFTER**：child tid 实参 = `*arg0`（对第一个参数解引用，`*&t1`）→ `__RVC_<prefix>thread_create(pthread_self(), *&t1, "loc")`。
- `pthread_join(tid, ...)` → AFTER：child tid = arg0 值传递。
- AFTER 语义必须：pthread_create 返回后子线程 id 才有效；join 返回后才有完整 HB 边。

### 11.3 RAII 锁守卫（TransformConcurrentGuardDecl）

`std::lock_guard<std::mutex> g(m);`（VarDecl 带 CXXConstructExpr 初始化，arg0 是 DeclRefExpr）：
- 取 `&m`（构造器首参的变量取地址）→ void\*；
- 在 DeclStmt **前**插 `__RVC_..._lock(pthread_self(), &m, loc)`，**后**插 `acquire` 回调（InsertMutexCallToBody）；
- 解锁语义依赖 RAII 析构——析构点未插桩（unlock 由用户代码里的显式 unlock 事件或缺失；这是已知近似）。

### 11.4 内存访问（TransformConcurrentMemAccess）

入口：conc-mem-deref/array/arrow/var 四个 matcher。

1. **读/写判定 isWrite**（父节点检查）：
   - `BinaryOperator::isAssignmentOp() && getLHS()==E`——**含全部复合赋值** `+= -= *= /= %= <<= >>= &= |= ^=`（isAssignmentOp 覆盖 BO_Assign 与 CompoundAssignOperator；早期只认 BO_Assign 导致 `x += 1` 漏写）；
   - `UnaryOperator::isIncrementDecrementOp()`——`++x x++ --x x--` 记为写（读-改-写，写与读写都冲突，单 write 事件足够）；
   - 其余为 read。
2. **取地址**：
   - `*p` → addr = p（指针本身）；
   - `a[i]` / `p->f` → addr = `&(整个表达式)`（UO_AddrOf）；
   - 全局变量 DeclRefExpr（conc-mem-var，generateDref=false）→ addr = `&var`。
   - 统一 `CK_BitCast` 到 `void*`。
3. **函数名**：`monitorPrefix + (isWrite ? "write" : "read")`，即 `__RVC_<spec>_write/read(pthread_self(), (void*)&addr, loc)`。
4. **deref 附加事件**：若 aspect 里存在 DEREF 切点且 monitorPrefix 非空 → 额外生成 `__RVC_<prefix>dref` 调用（按 .mop 的 before/after advice 类型插入）；仅对真正的指针解引用（\*p、a[i]、p->f），全局变量引用不生成。
5. 插入位置：表达式所在**父语句之前**（BEFORE）；插完 dref 后重新获取 compoundParent/parentStmt（AST 已变）再插 read/write。
6. 入口先重置 `isInCond/isInsertToLoop/isInsertLoopOnly/isIninit`——上一次调用走 cond/init/inc 分支留下的脏标志会让 getParentStmt 返回错误节点，造成自引用 CompoundStmt 环。
7. **conc-mem-var 的父节点防重**：沿 parent 上溯穿过 ImplicitCastExpr 后：
   - 父是 `UO_Deref`/`UO_AddrOf` → 跳过（前者由 conc-mem-deref 处理，后者是取地址非访问）；
   - 父是 ArraySubscriptExpr → 跳过（conc-mem-array 处理；`arr` 的 base 通常裹在 ArrayToPointerDecay 的 ImplicitCast 里，必须穿过去判断，否则 `&arr` 上叠出重复事件——已修）；
   - 父是 arrow MemberExpr → 跳过。
8. `handleConcMemArrow` 跳过函数成员（`ptr->method()` 的成员是 FunctionDecl：地址化成员函数指针 ConvertTypeForMem 崩）；`handleConcMemArray` 先下沉到最内层指针表达式检查 NOUR_Unevaluated；IKOS 安全行跳过。

### 11.5 ud()/astpos() 用户自定义切点（TransformUDStmt/TransformUDDecl）

- `ud("arraySubscriptExpr()")` 经 dynamic matcher 命中任意 Stmt/Decl，bind `udkeyN`；
- `astpos("idx:2,key:1")` 声明每个 advice 参数从匹配节点的**哪个 AST 相对位置**取值：`getParameterlist` 解析成 `[{key, [路径]}]`；路径语义：正数 = 沿 children 前进 n 步（1 起），负数 = 沿 parent 上溯 |n| 步（遇 VarDecl 转其 init / FunctionDecl 转 body），0 = 自身；
- ArraySubscriptExpr 特化：`vec.size()>=2` 时第一个参数取 `getIdx()`（下标表达式），第二个参数取数组长度（从 VarDecl 的 ConstantArrayType 构造 IntegerLiteral）——bound.mop 的数组越界检查 `Arraymap[key]=len; if(idx>=Arraymap[key]) ...` 即由此实现；
- 变量名含 "Point" 的参数对结果取 `UO_AddrOf`（地址语义）；
- 无 astpos 参数 → 直接无参调用插入。

### 11.6 main 注入（见 §12）

---

## 12. main 函数注入与探测器使能机制

`handleMain` → `TransformMainFunc(FunctionDecl)`（concurrentMode 时）：

```
int main(...) {                       int main(...) {
    ...                ⇒              __rvc_concurrent_init(pthread_self());
}                                     __RVC_set_deadlock(pthread_self());   // 若 -frv-deadlock
                                      __RVC_set_datarace(pthread_self());   // 若 -frv-datarace
                                      ...
                                  }
```

实现：`getOrCreateConcurrentInitFuncDecl("__rvc_concurrent_init")`（复用该 helper 造 setter 声明——同为 `void(pthread_t)` extern "C" 形状）→ DeclRefExpr → FunctionToPointerDecay → `pthread_self()` 实参 → CallExpr；`InsertToBody(initBody, stmts, nullptr, BEFORE)` + `replaceCompoundStmt`。

`__rvc_concurrent_init`（CPattern 生成）做三件事：打印初始化横幅、`__RVC_SPD_init(main_tid)`（注册主线程到 SPD tid_map 并初始化 VC）、`__RVC_RaceHB_parentinit(tid)`（主线程 ThreadStateRac 分配 tid=0）、`__rvc_pattern_init()`（清零 PatternMonitor）。

**使能链**：插件按 `-deadlock`/`-datarace` 注入 setter 调用 → setter 置 `__crv_enable_* = 1` → 每个 SPD/RaceHB handler 首行检查，未使能直接 return（探测器休眠）。这样一份监视器二进制可同时支持三种模式组合，无需分别为每个模式重新生成。`handleMain` 的另一职责（retainStmts 注入，sync 模式遗留）在 retainStmts 为空且非并发时直接跳过。

---

## 13. 运行时监视器 I：PATTERNTRACK 前向模式匹配

### 13.1 线程与 VC 基础设施

```c
int __rvc_pattern_get_thread_index(pthread_t tid);
// 线性扫 thread_ids[]（pthread_equal），未注册则分配新下标并清零 VC；
// 然后查 created_thread_ids[]：pthread_create 时父线程已把自增后的 VC 快照
// 存入 created_thread_vcs[] —— 子线程首次注册即继承（thread_create HB 边）。
```

锁/变量 VC 槽：`rvc_get_lock_vc(addr)` / `rvc_get_var_vc(addr)` 线性扫 + 满则 NULL（上限 256）。

### 13.2 事件处理 `__rvc_pattern_event(event_type, addr, loc)`

**Step 1 — VC 更新**（按 §7.2.1 的类别表）：

```
event_vc = copy(thread_vcs[t])
switch(category): 1/3 → merge(lock/var VC)     // acquire 信息进来
                  4   → 不预合并
increment(event_vc, t)
switch(category): 2/4 → 把 event_vc 拷给 lock/var VC   // release 信息发布
thread_vcs[t] = event_vc
```

**Step 2 — 多候选前向匹配**（注释标注的修复 #3/#4/#5）：

- **#5 全局候选列表**（废除每线程独立状态）：`candidates[64]`，每个 `{matched_pos, matched_vcs[], matched_addrs[], ...}`。
- 对每个已有候选（从高下标往低扫，新 fork 的候选不会在本事件内被重复处理）：
  - 下一位置事件类型不匹配 → skip；
  - **#4 地址一致性**：`next_pos>0 && matched_addrs[0] != addr` → skip（模式所有位置必须同一地址/对象）；
  - **独立性检查（预测核心）**：`next_pos>0` 时取 `prev_vc = matched_vcs[next_pos-1]`，若 `rvc_vc_happens_before(event_vc, prev_vc)`（新事件 HB-先于前一事件）→ skip。**只拒绝逆向 HB**；正向（prev HB event，自然顺序吻合模式）与并发（可重排）都放行——这就是"预测"：并发事件对可以重排成模式要求的顺序。
  - **#3 fork 语义**：`next_pos>0` 时复制候选到新槽再推进（原候选保留给其它事件推进机会）；`next_pos==0`（新候选第一格）原地推进。
  - 推进后 `matched_pos == RVC_PATTERN_LEN` → `violation_detected=1` + `__rvc_pattern_report()`。
- 事件匹配位置 0 → 新建候选。
- `rvc_vc_happens_before(vc1, vc2)`：逐分量 `vc1<=vc2` 且至少一分量严格小于（真 HB）。

**注意**：`runtime/pattern_runtime.c`（librv_monitor.a 里的独立 C 版）用的是**严格独立性**——正逆 HB 都拒绝（为数据竞争 soundness）；CPattern 生成的版本放宽为只拒绝逆向。两处不一致是历史演进结果（pattern_runtime.c 是早期独立库，实际链路用的是生成代码）。

### 13.3 wait 的专用处理 `__rvc_pattern_wait_event`

wait = acquire(mutex) + release(condvar) 的复合：
```
merge(mutex VC); merge(condvar VC); increment; copy(event_vc → condvar VC); commit
```
然后走与普通事件相同的候选匹配 + 事件日志 + 后向检查。

### 13.4 报告 `__rvc_pattern_report`

遍历所有完整匹配的候选：逐位置打印 `事件名 at loc=%s`；取最后位置的 loc；执行内嵌的 `@match` handler（`__RESET` 已替换为 `__RVC_<spec>reset()`——reset 体 = 重新 `__rvc_pattern_init()`）。

---

## 14. 运行时监视器 II：后向预测匹配

**动机（POPL'24 风格）**：前向匹配只能发现"按到达顺序即构成模式前缀"的序列；若模式的**最后一个事件先到**、前面的事件在日志里（且相互并发/逆序），需要"后向补全"。

机制（CPattern 生成）：

```c
// 每个事件（含 wait）处理后：
if (event_log_count < RVC_MAX_EVENTS) { event_log[...] = {type, addr, vc, loc}; count++; }
__rvc_backward_check(mon, event_type, addr, loc, &event_vc);
```

```c
static void __rvc_backward_check(...) {
    cur_log_idx = event_log_count - 1;             // 当前事件视为最后入日志者
    for (trigger = 0; trigger < PATTERN_LEN; ++trigger) {   // 当前事件充当模式第 trigger 位
        if (pattern_events[trigger] != event_type) continue;
        chosen[trigger] = cur_log_idx;  pos_vcs[trigger] = event_vc;
        __rvc_backward_fill(mon, chosen, pos_vcs, 0, addr, loc, event_vc, cur_log_idx);
    }
}

static void __rvc_backward_fill(..., int pos, ..., int cur_log_idx) {
    while (pos < LEN && chosen[pos] >= 0) pos++;   // 跳过已填位（含 trigger）
    if (pos == LEN) {                              // 全部填满 → 终检
        for (k = 1..LEN-1)
            if (hb(pos_vcs[k], pos_vcs[k-1])) return;  // 相邻位不得正向有序
        violation_detected = 1; 打印 + @match handler; return;
    }
    for (i = 0; i < cur_log_idx; ++i) {            // 只用当前事件之前的历史
        if (i 已被 chosen 使用) continue;
        if (log[i].event_type != pattern_events[pos]) continue;
        if (log[i].addr != addr) continue;         // 地址一致
        chosen[pos] = i; pos_vcs[pos] = &log[i].vc;
        递归 fill(pos+1);
    }
    chosen[pos] = -1;   // 回溯
}
```

要点：
- 后向匹配的合法性由**终检**保证：相邻模式位置不得正向 HB（允许并发或逆序）——与前向的"只拒绝逆向 HB"对称，整体语义是"存在可行重排使模式成立"。
- 事件日志有界（1024 条），超出即停止记录（无淘汰策略——长程序上后向预测会退化为只前向）。
- 复杂度：每次事件最坏 O(PATTERN_LEN! × log) 的回溯，实际模式长度 ≤3~4。

---

## 15. 运行时监视器 III：SPD-Online 死锁预测算法

**目标**：size-2 锁序环（线程 t 持 l' 等 l，线程 u 持 l 等 l'）的**同步保持**预测——即存在一个保持同步语义（HB 可行）的调度使两线程互相等待。在**锁请求事件**（`pthread_mutex_lock` 调用**之前**）评估，先于真实挂死报警。

### 15.1 数据结构（CPattern 生成）

```cpp
struct DeadVC { std::vector<unsigned> clock; join(); leq(); resize(); }   // 动态长度 VC

struct SPD_CSEntry  { uint64_t gen; DeadVC C_acq; bool has_rel; DeadVC C_rel; };
// 线程 t 在锁 l 上的一次临界区：获取代数/获取时 VC/是否已释放/释放时 VC

struct SPD_AcqEntry { DeadVC C_pred; DeadVC C_acq; uint64_t gen; };
// 线程 t 持 l_held 时获取 l 的记录：获取前 VC / 获取后 VC / 代数

using SPD_Pattern4 = std::tuple<int, void*, int, void*>;  // ⟨u, l', t, l⟩

struct SPDOnlineState {
    unordered_map<unsigned long,int> tid_map;      // pthread_t → idx（g_spd_tid_mtx 保护）
    map<int, DeadVC>                 C;            // idx → 当前 VC
    map<int, set<void*>>             held;         // idx → 当前持锁集
    unordered_map<void*, DeadVC>     LW;           // 变量 → 最后写 VC（读同步用）
    unordered_map<void*, uint64_t>   gcnt;         // 锁 → 单调计数（配 dedup）
    uint64_t gen = 0;                              // 全局代数
    map<pair<int,void*>,        deque<SPD_CSEntry>>  cshist;  // (t,l) → 临界区历史
    map<tuple<int,void*,void*>, deque<SPD_AcqEntry>> acqhist; // (t,l,l_held) → 获取历史
    set<void*>                      all_locks;
    map<SPD_Pattern4, DeadVC>       I;             // 模式 → 累积约束 VC（下界）
    map<SPD_Pattern4, size_t>       acq_ptr;       // 模式 → acqhist 扫描游标（单调）
    set<pair<uint64_t,uint64_t>>    reported;      // (gen,gen) 去重
};
extern std::atomic<int> g_spd_next_tid{0};          // VC 维度 = 当前线程总数
static std::mutex g_spd_tid_mtx, g_spd_mtx;  static SPDOnlineState g_spd;
```

### 15.2 事件处理

**`__RVC_SPD_lock(tid, l, loc)`**（锁请求**前**调用）：

```
if (!__crv_enable_deadlock) return;
t = 注册/查找 idx;  lock(g_spd_mtx);
C[t].resize(n);
if (held[t].count(l)) return;          // 幂等守卫：并发模式下 pthread_mutex_lock 被
                                       // 双重包装（内建 sync 插桩 + 用户 lock 事件切点），
                                       // 同一 acquire 触发两次；重复调用见 l 已在持锁集 →
                                       // 直接返回，避免记出 (l==l') 的伪自环
C_pred = C[t];                          // 获取前快照
held_old = held[t];
C[t][t] += 1;  gcnt[l] += 1;  held[t].insert(l);  all_locks.insert(l);
cur_gen = gen++;
cshist[(t,l)].push_back({cur_gen, C[t], false, {}});        // 临界区开
for (lp in held_old)
    acqhist[(t,l,lp)].push_back({C_pred, C[t], cur_gen});   // 每个已持锁 lp 记一条获取
// —— 预测检查：t 持 held_old 中任意 lp 时取 l；寻找 u 持 l 取 lp 的历史 ——
for (u ≠ t) for (lp in held_old) {
    pat = ⟨u, lp, t, l⟩;
    I_in = get_I(pat);  I_in.join(C_pred);
    r = spd_check_locked(u, lp, t, l, I_in);     // 见下
    I[pat] = r.I;
    if (r.deadlock) {
        (a,b) = sorted(cur_gen, r.paired_gen);   // 线程/锁对也随之交换
        if (reported.insert({a,b}).second) spd_print_deadlock(ta,la,tb,lb,loc);
    }
}
```

**`spd_check_locked(u, lp, t, l, I_in)`**：

```
q = acqhist.find((u, lp, l));   if 无 → {false, I_in, 0}
ptr = &acq_ptr[pat];                     // 每模式单调游标（旧条目已判过不再判）
while (ptr < q.size()) {
    e = q[ptr];
    I_in.join(e.C_pred);                  // 累积：u 获取 l 前也必须看不到这些
    I_in = spd_comp_closure_locked(I_in); // 传递闭包（见下）
    if (!e.C_acq.leq(I_in))               // u 的获取发生在 I_in 之后 ⇒ HB 于 t 的获取
        return {true, I_in, e.gen};       // ⇒ 两个获取可"同时"处于持锁态 ⇒ 死锁可预测
    ++ptr;
}
return {false, I_in, 0};
```

**`spd_comp_closure_locked(T)`**（同步保持判定的核心——把"临界区可重排并发"传播开）：

```
repeat until fixed:
  for (lock in all_locks):
    found = 对每个线程 t 找 cshist[(t,lock)] 中最后一个 C_acq.leq(T) 的条目
    e_star = found 中 gen 最大者
    for (e in found, e≠e_star, e.has_rel):
        T.join(e.C_rel)      // T 看不到 e 的获取 ⇒ 也不应看到（传播）其释放前序
```

含义：若线程 u 在 T 之外（HB 上与 T 并行）持有过 lock，则其它线程在 lock 上的、与 u 临界区交叠的临界区释放信息也要并入 T——直到不动点。这保证预测出的死锁在**某个保持同步的调度**里真实可达。

**`__RVC_SPD_unlock(tid, l)`**：`C[t][t]++`；把 `cshist[(t,l)].back()` 补全 `has_rel=true, C_rel=C[t]`；`held[t].erase(l)`。

**`__RVC_SPD_read/write(tid, x)`**：读写同步（变量最后写 VC `LW`）：read = `C[t].join(LW[x]); C[t][t]++`；write = `C[t][t]++; LW[x]=C[t]`。让非锁共享变量的依赖也进入 HB。

**`__RVC_SPD_create(parent, child)`**：注册 child idx；`C[child] = C[parent]`（继承）；`C[parent][parent]++`。

**`__RVC_SPD_join(tid, child)`**：`C[t][t]++; C[t].join(C[child]);` 从 tid_map/C/held **清除 child**（防 pthread_t 复用——参考 RaceHB join 的做法）。

**报告格式**：

```
======================================
[SPDOnline] SYNC-PRESERVING DEADLOCK PREDICTED (size-2)
  Thread %d waits for lock %p
  Thread %d waits for lock %p
  observed at %s
======================================
```

**限制**（README 声明）：需要两个线程的锁序**被并发地观察到**——纯串行（一个线程完全跑完另一个才启动）不会触发。size-2 环限定。

---

## 16. 运行时监视器 IV：RaceHB 数据竞争检测算法

FastTrack 风格的 epoch/VC 混合算法（CPattern 生成）。

### 16.1 数据结构

```cpp
struct Epoch { unsigned time; int tid; };            // (c, t) 线程 t 的第 c 步
struct VectorClock { vector<unsigned> clock; join(); leq();
                     epochHB(e) { return clock[e.tid] >= e.time; } };
struct VarMeta  { Epoch W; Epoch R_epoch; VectorClock R_vc; bool read_is_vc; };
                 // 每变量：最后写 epoch；读集（epoch 或 VC 二态，read_is_vc 升格）
struct LockMeta { VectorClock vc; };                 // 每锁：release VC
struct ThreadStateRac { int tid; VectorClock vc; pthread_t ptid; };

static int g_next_tid, g_num_threads;                // g_tid_mtx 保护
static unordered_map<unsigned long, ThreadStateRac*> g_ts_map;   // pthread_t → 状态
static unordered_map<void*, VarMeta>  g_var_meta;    // g_var_mtx
static unordered_map<void*, LockMeta> g_lock_meta;   // g_lock_mtx
static set<tuple<void*,int,string>>   g_reported;    // g_report_mtx：报告去重
```

### 16.2 线程生命周期

- `__RVC_RaceHB_parentinit(main_tid)`：主线程 tid=0，`vc[0]=1`，入 g_ts_map。
- `create(parent, child)`：child 分配新 tid；`child.vc = parent.vc`（继承）；`parent.vc[parent.tid]++`；`child.vc[child.tid]=1`。
- `join(tid, joined)`：`ts->vc.join(joined_ts->vc)`；从 map 删除并 `delete joined_ts`（防 pthread_t 复用导致串扰）。
- `getTSRac(tid)`：map 查找；未命中 `yield()` 自旋重试（子线程首个事件可能先于 create 调用返回注册的极端交错）；命中后按 `g_num_threads` 扩容 VC。

### 16.3 同步原语

- `__RVC_RaceHB_lock(tid, lock)`（由 **acquire 回调**在锁成功后调用）：`ts->vc.join(g_lock_meta[lock].vc)`——吸收上一个 release 的 HB。
- `__RVC_RaceHB_unlock(tid, lock)`：`lmeta.vc = ts->vc; ts->vc[ts->tid]++`——发布 + 自增。

### 16.4 冲突检查

`currentEpoch(ts) = (ts->vc[ts->tid], ts->tid)`。

**checkRead(ts, addr, loc)**（g_var_mtx 下）：
1. W-W→W-R：`W` 非空且 `!ts->vc.epochHB(W)` → **写-读竞争**，报告 (READ, W)；
2. 读状态更新（epoch 二态升格）：
   - 无读记录：`R_epoch = cur`；
   - 同线程：覆盖 `R_epoch = cur`；
   - 当前线程 HB-后于 R_epoch：覆盖；
   - 否则（跨线程并发）→ 升格 `R_vc`：装 R_epoch 与 cur 两个 epoch，`read_is_vc = true`；
   - 已是 VC：`R_vc[tid] = max(R_vc[tid], cur.time)`。

**checkWrite(ts, addr, loc)**：
1. `W` 非空且 `!epochHB(W)` → **写-写竞争**；
2. 读集检查：
   - epoch 态：`!epochHB(R_epoch)` → **读-写竞争**（报告 R_epoch）；
   - VC 态：遍历每个读者 i 的 epoch `(R_vc[i], i)`，`!epochHB` → 报告（找到即 break）；
3. `W = cur`；读状态清零（`R_epoch` 空、`R_vc` 空、`read_is_vc=false`）。

**reportRace**：去重键 `(addr, 当前 tid, loc 字符串)`；打印：

```
======================================
[RVC] DATA RACE DETECTED
  Address: 0x...
  Current thread N performs READ|WRITE
  Conflicting with thread M at epoch (c, M)
  Location: test.c:8:5
======================================
```

入口 `__RVC_RaceHB_read/write` 首行 `if (!__crv_enable_datarace) return;`。

**插桩前提**：内存访问事件只在 `-frv-datarace` 时由 conc-mem-\* matcher 插桩（§9.2），且锁的 HB 由 lock/acquire/unlock 事件建立——因此检测语义完整依赖三组事件同时存在（datarace 模式下全部注册）。

---

## 17. 静态运行时库 librv_monitor.a

`runtime/` 编成静态库（`CMakeLists: file(GLOB *.c *.cc)` → `librv_monitor.a`，链 pthread）：

1. **concurrent_runtime.cc**：`__concurrent_lock/acquire/unlock/signal/wait/memory_read/memory_write` 的 **printf 观测桩**（`[LOCK] tid=... loc=...`）。用途：`monitorPrefix` 为空（即未进入 EffectiveConcurrent 却有 sync/concurrent 插桩路径，或非 CPattern shell 的 mop 在并发模式下）时，插桩调用名回退到 `__concurrent_*`，由本库兜底链接。生产探测器不用它。
2. **pattern_runtime.c/.h**：PATTERNTRACK 的**独立 C 实现**（`PatternMonitor` + `pattern_event_full`，含 PATTERN_VC_\* 类别宏与**严格独立性**版本的多候选匹配——正逆 HB 都拒绝）。设计上是算法的参考实现/早期库；实际 `-frv` 链路使用 CPattern 生成进 libaspect.a 的版本（两者算法同源、独立性判定宽松度不同，见 §13.2 注意）。`concurrent_runtime.h` 中注释明确：`__rvc_pattern_*` 声明由 CPattern 生成在 `__RVC_*_Monitor.h`，**不要**在此重复声明以免签名冲突。

---

## 18. 项目级构建支持

### 18.1 设计：共享 aspect 模式

问题：100 个源文件的项目若每文件都跑 cmop/rv-monitor（Java 启动 ~秒级）代价不可接受，且 aspect/监视器只需生成一次。
方案：**预生成一次** aspect（用 dummy 文件走一遍单文件模式管线），之后每文件 `-frv-aspect-dir=<dir>` 复用；链接由包装器统一处理。

### 18.2 ConcurrentRV.cmake（cmake 项目）

- 变量（-D 或环境变量，脚本内 fallback 到 env 使顺序无关）：`RV_MOP`（可选）、`RV_CONCURRENT`、`RV_DEADLOCK`、`RV_DATARACE`、`RV_ASPECT_DIR`（默认 `${CMAKE_BINARY_DIR}/crv-aspect`）；三者全空则 FATAL_ERROR。
- 无 `RV_MOP` 时用 resource dir 的 `crv_default.mop`。
- 预生成：`file(WRITE _dummy.c "int main(void){return 0;}")` → `execute_process(clang $FRV_FLAGS dummy.c -c -o dummy.o)`（WORKING_DIRECTORY=aspect dir，使 `./<prefix>aspect/` 落在正确位置）→ 校验 `<prefix>MonitorAspect.ah` 存在 → 拷出文件、清理。
- 设置 `CMAKE_C_FLAGS`/`CMAKE_CXX_FLAGS` = `-frv=<mop> -frv-aspect-dir=<dir> [-frv-concurrent] [-frv-deadlock] [-frv-datarace]`（前插，FORCE cache）。
- 设置 `CMAKE_EXE_LINKER_FLAGS`：

```
-Wl,--whole-archive <dir>/libaspect.a <res>/librv_monitor.a -Wl,--no-whole-archive
-lpthread -lstdc++
```

  `--whole-archive` 的必要性：LINKER_FLAGS 位于用户对象**之前**，无它则监视器符号（只被用户对象引用）不会被拉入。

### 18.3 crv-scan + crv-cc（make 项目，当前推荐）

对齐 `ikos-scan` 的透明模型：`crv-scan [选项] <命令>` 只把 `CC`/`CXX` 指向
`crv-cc`/`crv-c++`，**不设置或覆盖 `CFLAGS`/`CPPFLAGS`/`LDFLAGS`**，因此项目自己的
`-O2/-I/-D/-std` 原样保留。

```sh
crv-scan ./configure                     # 普通 clang 引导，不插桩
crv-scan --mop=/abs/prop.mop make        # 全插桩
crv-scan --mop=/abs/prop.mop --ikos make # 整程序分析 + 剪桩
```

`crv-cc` 的注入规则（只追加，不删除）：

| 调用形态 | 行为 |
|---|---|
| 编译（`-c/-S/-emit-llvm`） | argv 原样 + `-frv... -frv-aspect-dir=...` |
| 链接（无源文件） | argv 原样（剥掉 `-frv*`）+ `--whole-archive libaspect.a librv_monitor.a --no-whole-archive -lpthread [-lstdc++]` |
| 编译+链接一体 | 逐源 `-c` 到临时 `.o`，再按源在 argv 中的原位置替换后链接（保持静态库顺序） |
| `-E/-M/-MM/-fsyntax-only/--version` | 纯透传 |

aspect 目录在 `crv-cc` 首次调用时**懒生成**（stamp 校验 + `mkdir` 原子锁，`make -j` 安全）；
生成后搬运原有 monitor 头补丁（`_GNU_SOURCE`、`config.h`、`RVC_dump(void)`、`stdbool.h`）。
`EXTRA_CFLAGS` 被明确拒绝：项目 flag 已完整保留，不再需要补回。

### 18.4 crv-build / crv-make（已删除）

旧实现通过 make 命令行**整体覆盖** `CFLAGS`（`CFLAGS="$FRV ... -frv-aspect-dir=..."`）
和 `LDFLAGS`，导致项目 `-O2/-I/-D` 丢失、基线口径不可比。`crv-scan` 验证通过后两者已删除；
旧命令映射：
`crv-make` ≡ `crv-scan make`；`crv-build RV_MODE=none/rv/ikos` ≡
`crv-scan --no-instrument make` / `crv-scan make` / `crv-scan --ikos make`。

### 18.5 手工多文件（README 文档化的第三条路）

```
1) dummy 编译预生成 aspect（mv <prefix>aspect/* 到目标目录）
2) 每文件：clang $FRV -frv-aspect-dir=$ASPECT x.c -c -o x.o
3) 链接：clang++ x.o... $ASPECT/libaspect.a $RESDIR/librv_monitor.a -lpthread
```

---

## 19. 构建系统与安装布局

### 19.1 顶层（concurrent-rv/CMakeLists.txt）

`add_subdirectory(antlr plugin runtime cmop-rv)`；`concurrent-rv-install` 目标把产物拷进 `build/lib/clang/<ver>/`：

| 产物 | 目标位置 |
|---|---|
| `libConcurrentRV.so`（MODULE，`-fno-rtti`，链 crv_antlr + libclangDynamicASTMatchers.a，`-Wl,-z,undefs` 让符号由宿主 clang 解析） | `<res>/libConcurrentRV.so` |
| `librv_monitor.a` | `<res>/librv_monitor.a` |
| `cmake/ConcurrentRV.cmake` | `<res>/cmake/` |
| `bin/crv-scan`、`bin/crv-cc`、`bin/crv-c++` | `<res>/bin/` |
| `bin/crv-ikos-merge.py` | `<res>/bin/`（`crv-scan` 的内部 helper，不进 PATH） |
| `mop/crv_default.mop` | `<res>/concurrent-rv/mop/` |

`cmake --build . --target install` 额外把 `crv-scan`、`crv-cc`、`crv-c++` 装到 `<prefix>/bin`（已在 PATH 上，可直接调 `crv-scan`）；`crv-ikos-merge.py` 只留在 `<res>/bin/`——`crv-scan` 找不到同目录的它会回退到 `<res>/bin/`。注意 `copy_if_different` 只覆盖不删旧文件，改布局后残留拷贝需手工清理。

cmop/rv-monitor（若 java+mvn 存在）由 `crv-tools-install` 装到 `<res>/cmop-rv/`；缺失则告警跳过（用户可手动 mvn package + `CLANG_RV_CMOP`/`CLANG_RV_RV_MONITOR`）。

### 19.2 依赖

- JDK 8（rv-monitor 用 JAXB，Java 11+ 移除）+ Maven 3.6+，首次构建需联网。
- 构建开关：`-DCLANG_BUILD_CONCURRENT_RV=ON`。

---

## 20. -frv-ikos：静态分析剪枝插桩

### 20.1 逐 TU 模式（-frv-ikos）

**思路**：对用户性质（-frv=）插桩前，先跑 IKOS 的缓冲区溢出分析（`ikos -a=boa --format=json --status-filter=safe,error,warning --report-file=<json>`，`--rm-db -q`，`-I <aspectdir>` 使含监视器头的源可编译），把 IKOS **证明安全**的源行的数组访问插桩跳过（运行时检查冗余）。

**Driver 侧**（Clang.cpp，未提交工作树新增）：`findRVTool("CLANG_RV_IKOS","ikos")` → 生成 `<TmpDir>/ikos_result.json` → `-plugin-arg-ConcurrentRV -ikos=<json>`。仅 `RVIkos && RV` 时生效（否则 warn unused）。

**插件侧**（CXXCodeRefactorMatcher）：

- `loadIkosResult()`：llvm::JSON 解析报告三段：
  - `files[]`：`id → path`，再 `sys::fs::getUniqueID(path)` 转 `(device, inode)`——**用 UniqueID 匹配而非路径拼写**（IKOS 记录的是 debug 信息里的绝对路径，与编译时相对路径无关；临时文件消失时仅视为未知，不误判安全）。
  - `statements[]`：`id → (file_id, line)`。
  - `reports[]`：只取 `kind==21(BUFFER_OVERFLOW_GETS)||22(BUFFER_OVERFLOW)` 且 `status==0(ok)` 的 → 该 (UniqueID, line) 记入 `ikosSafeLines`。数值与 `ikos/analyzer/python/ikos/enums.py` 对齐。
  - 任何解析失败 → 空集合 + 告警，回退全量插桩（保守）。
- `isIkosSafeLine(Expr)`：先 `getExpansionLoc` 归位再查文件——**宏展开**的表达式的 `getFileEntryForID(getFileID(begin))` 返回 null，不归位就永远拿不到 UniqueID；行号用 **presumed**（宏**使用**处）而非 spelling（宏**定义**处），因为 IKOS 的 DWARF 行号和我们写给监视器的 loc 串（`SourceLocation::printToString`）报的都是展开点。命中 `ikosSafeLines` → true。（历史：早期版本直接用 `getFileID(begin)` + spelling 行号，导致**所有宏数组访问从未被剪**；bzip2 上实测漏剪 126 个已证安全的宏站点。）
- 应用点：`handleArrayExpr`（deref 数组）与 `handleUDStmt`（ud 匹配到 ArraySubscriptExpr 时）；其余 Stmt 类型不受缓冲区分析覆盖，**总是插桩**。实测（IKOStest）调用点从 12 剪到 3。

### 20.2 整程序模式（`-frv-ikos-report` / `crv-scan --ikos`）

逐 TU 模式有两点不足：**每个源文件跑一遍 IKOS**（pigz 13 个 TU ≈64s，且被迫 `-j1`），以及**入口点要靠 `-ast-dump` 猜**（IKOS 只分析入口可达的函数，而项目里绝大多数 TU 没有 `main`）。整程序模式把分析对象换成**每个可执行文件链接后的 bitcode**，对齐 `ikos-scan` 的做法，分两遍：

**Pass A（`crv-scan --ikos`）**：

1. `IKOS_SCAN_NOTIFIER_FILES=1 make CC/CXX/LD=ikos-scan-cc/c++`——`ikos-scan-cc` 先跑真实编译，再把每个 `.c` 编成 `.bc`（`-emit-llvm -g -O0 -D__IKOS__`），用 `llvm-objcopy --add-section .llvm_bc=<路径>` 把 bc 绝对路径塞进 `.o` 的 ELF section；链接时链接器把这些 section 累积进可执行文件，`llvm-objdump -s --section=.llvm_bc` + `llvm-link` 还原出整程序 `<exe>.bc`；同时写 `<exe>.ikosbin`（JSON `{exe,bc}`）标记。
2. 对每个 `.ikosbin` 跑**一次** `ikos -q -a=boa --format=json --status-filter=safe,error,warning --report-file=<exe>.json <exe>.bc`；入口即真正的 `main`。
3. `crv-ikos-merge.py` 汇总各报告：取 `kind∈{21,22}`（BUFFER_OVERFLOW_GETS/BUFFER_OVERFLOW）且 `status==0` 的语句，归约成 `(绝对路径, 行号)` 集合，跨 exe 去重、重编号，按**同一 JSON schema** 输出 `<workdir>/ikos_project.json`（只留必要字段，顺带给插件减负）。

**Pass B**：`clean` 后 `RV_IKOS_REPORT=<ikos_project.json> crv-scan --mop=... make`；driver 走 `-frv-ikos-report` 分支——**完全不调用 ikos**，直接 `-plugin-arg-ConcurrentRV -ikos=<json>`。插件侧 `loadIkosResult` / `isIkosSafeLine` **一行未改**：它按 `(device, inode, line)` 匹配，与报告来源无关，所以整程序报告天然对齐。

**与逐 TU 的关系与边界**：

- 每可执行文件只跑一次 IKOS，**可 `-j8`**（不再有 per-TU db/json 竞争）；入口是 `main`；跨 TU/内联精度更高。
- 只分析**被链接进可执行文件**的代码：未链接的库成员、从未被调用的函数不产生安全事实 → 保持全插桩（保守、sound）。
- Pass A 与 Pass B 必须用**同一套 `-D/-I`**（都经 `EXTRA_CFLAGS`），否则两遍行号可能错位。
- 纯静态库项目（不产出可执行文件）没有 `.bc`，无法剪桩。
- 生成源在两遍之间被重写导致 inode 变化 → 只少剪（安全）。

**实测**（`ikos/test-for-TrustC/RealCode/`，`bound.mop`；口径 = `__RVC_Array_array` 调用数）：demo `17→13`（−23.5%），bzip2 `1494→1264`（−15.4%）。修复 §20.1 的宏展开问题前 bzip2 只有 `1494→1393`（−6.8%），即该修复把剪桩量提高了约 2.3 倍。

---

## 21. 测试体系

`test/`，lit ShTest（`lit.cfg.py`：suffixes=['.txt']，`%clang` 替换，feature `crv`）：

| 用例 | 验证 |
|---|---|
| `assert_demo` | NullCheck.mop（ere）非并发：allocResult 事件触发 |
| `assert_fail` | FailCheck.mop：assert 失败路径 |
| `Assign` | assign 切点 |
| `race_simple` | 自定义 mop + 并发：`pattern: unlock write` 违规打印 |
| `deadlock_only` | `-frv-deadlock` 单独：`[SPDOnline] SYNC-PRESERVING DEADLOCK PREDICTED` 且无 RACE 输出（RACE-NOT） |
| `datarace_only` | `-frv-datarace` 单独：`[RVC] DATA RACE DETECTED` 且无 SPDOnline（SPD-NOT） |
| `combo` | 三模式齐上：COMBO 同时 check SPDOnline 与 DATA RACE（timeout 30 包裹，环可能真死锁） |
| `cmake_proj` | 项目模式（a.c b.c + CMakeLists） |
| `IKOStest` | bound.mop（ud/astpos 数组越界）+ overrun 用例 + install.sh 手工管线 |

---

## 22. 端到端示例剖析

`test/race_simple`（`clang -frv=race_simple.mop -frv-datarace test.c ...`）的 `_instrumentation.i`（-print 导出）实证插桩形态：

```c
void *writer_thread(void *arg) {
    __RVC_race_simple_lock(pthread_self(), &mutex, "test.c:19:5");   // ① conc-ptm before
    pthread_mutex_t *key_1;                                            // ② aspect args 切点（.ah advice）
    key_1 = &mutex;
    __RVC_race_simple_lock(pthread_self(), key_1, "test.c:19:5");     // ③ ②的监视器调用
    pthread_mutex_lock(&mutex);                                        // 原语句
    __RVC_race_simple_acquire(pthread_self(), &mutex, "test.c:19:5"); // ④ acquire 后回调
    __RVC_race_simple_write(pthread_self(), &shared_data, "test.c:20:5"); // ⑤ conc-mem-var 写
    shared_data = 1;
    __RVC_race_simple_read(pthread_self(), &shared_data, "test.c:21:46"); // ⑥ printf 参数读
    __RVC_race_simple_unlock(pthread_self(), &mutex, "test.c:22:5");
    pthread_mutex_unlock(&mutex);
    ...（②③ 对 unlock 重复一遍）
}

int main() {
    __rvc_concurrent_init(pthread_self());      // 并发初始化
    __RVC_set_datarace(pthread_self());         // -frv-datarace 使能
    pthread_create(&t1, 0, writer_thread, 0);
    __RVC_race_simple_thread_create(pthread_self(), *&t1, "test.c:38:5");  // AFTER + 解引用
    ...
}
```

可见：**同一锁事件被双份插桩**（①内建 conc-ptm 与 ③aspect args 切点）——这正是 SPD `__RVC_SPD_lock` 里幂等守卫存在的原因；⑤⑥证明全局变量读写被 conc-mem-var 完整捕获（连 printf 的实参读也算）。

---

## 23. 关键设计决策、已知陷阱与历史修复

写报告时这些"为什么"最有价值：

1. **三参数解耦**（`-frv`/`-frv-deadlock`/`-frv-datarace` 独立组合）：早期 `-frv-concurrent` 会自动连坐启用两个探测器；重构后各模式独立，探测器用内置 `crv_default.mop` 脚手架驱动管线、用 `__crv_enable_*` 运行时门控，一份监视器服务所有组合。
2. **enable setter 必须收 `pthread_t`**：`patchRVSignatures` 跳过首参已是 pthread_t 的函数；setter 若是 `void(void)` 会被当普通 `__RVC_*` 二次改签名导致原型错乱（沉默失败根因之一）。插件 `injectEnable` 直接复用 `getOrCreateConcurrentInitFuncDecl`（同为 `void(pthread_t)` extern "C" 形状）。
3. **tid 注入按参数类型而非模式**（CreateCallExpr）：CPattern 对任何 `pattern:` mop 都生成 `(pthread_t, void*, char*)` 包装——非并发 pattern mop 也如此；按 concurrentMode 判定会漏 tid → CGCall.cpp:4188 崩溃。
4. **C 链接的合成声明**（getOrCreateConcurrentInitFuncDecl/CreatePthreadSelfCall）：合成的 `pthread_self`/`__rvc_*` 声明必须包进 `LinkageSpecDecl(lang_c)`，否则 C++ mangle 与 libc/extern "C" 定义对不上（undefined reference）。
5. **RESULT 实参 cast 丢失**：把捕获表达式改写为另一调用的实参时隐式 BitCast 会丢，须按原实参类型重包（CGCall 4188 的另一来源）。
6. **derefPointer 类型过滤的通配规则**（checkTypeInDeref）：`derefPointer(key)`（void\* 参数）时 derefTypeList 里装的是绑定**名**而非类型，子串匹配永不命中；规则：列表无任何含 `*` 的真类型 → 通配；`void*` 匹配一切；否则子串匹配。
7. **内存访问防重**（conc-mem-var）：数组 base 裹在 ImplicitCast(ArrayToPointerDecay) 里，必须穿透隐式转换找真实语义父节点，否则 `&arr` 与 `&arr[i]` 双事件。
8. **复合赋值/自增自减是写**：`isAssignmentOp()` 覆盖 CompoundAssignOperator、`isIncrementDecrementOp()`——否则 `x += 1` 记成读，写-写竞争漏报。
9. **AST 改写后的脏标志与父映射**：TransformConcurrentMemAccess 入口重置 isInCond 等标志（防自引用 Compound 环）；setCompoundStmt 后 `updateParentMap`；isInTemplate 带父链环检测。
10. **循环头/未求值上下文/模板跳过**：分别对应 CGExpr 2894 / 2771 / 模板实例化崩溃（§9.5）。
11. **`-print` 默认关**：StmtPrinter 递归在深嵌套大函数（Phoenix MapReduceScheduler.c + -frv-datarace）栈溢出 SIGSEGV；插桩本体是内存改写，导出仅调试用。
12. **监视器头按 pattern 名命名**：driver 扫描 aspect 目录找真实 `__RVC_*_Monitor.h`，词干回退（bound.mop → `__RVC_Array_Monitor.h`）。
13. **--whole-archive（项目模式链接）**：LINKER_FLAGS 在用户对象前，无它监视器符号拉不进来。
14. **pthread_t 复用**：join 后从 tid_map/g_ts_map 删除并释放 ThreadStateRac（RaceHB/SPD 都做）。
15. **SPD 幂等守卫**：锁事件双插桩（§22）下防伪自环 `(l==l')`。
16. **getUniqueID 反语义坑**（ikos）：`error_code` 非零=失败；vanished 文件按"未知"处理。
17. **死锁检测的观察前提**：两线程锁序需并发出现（串行完成不触发）；size-2 限定。
18. **事件日志有界**：1024 条后停录，后向预测在超长程序退化为前向。
19. **lock_guard 只插获取**：析构 unlock 未插桩（RAII 近似）。
20. **assert 重定位**：事件体内联 assert 必须搬到 `if(loc==NULL)` 守卫前执行。

---

## 24. 与其他工具的关系

- **`-fmemsafe`**：TrustC 固定内存安全插桩（null deref/缓冲溢出），性质内置、非预测；`-frv` 性质用户可编程 + 预测并发检测。二者是并列的 TrustC 能力。
- **JavaMOP/cmop**：cmop 是 JavaMOP 的 C 前端 fork（输出从 AspectJ 改为 .ah aspect 中间语言 + .rvm）；本工具复用其规约解析与 rv-monitor 管线，把监视器生成壳换成 CPattern（向量时钟预测监控）并扩展 SPD/RaceHB。
- **IKOS**：`-frv-ikos` / `-frv-ikos-report` 把 IKOS boa 缓冲区分析当作**剪枝预言机**（sound 的"安全行"可跳过运行时检查），是静态+动态混合验证的结合点；喂法分逐 TU 与整程序报告两种（见 §20）。
- **理论参照**：PATTERNTRACK 的预测匹配与 POPL'24 事件重排思想对齐（CPattern 注释直接引用 "POPL24 predictive matching"）；RaceHB 是 FastTrack（epoch/VC 混合）谱系；SPD-Online 实现同步保持（sync-preserving）死锁预测。

---

## 附录 A：文件 ↔ 职责速查

| 文件 | 行数 | 职责 |
|---|---|---|
| `plugin/src/main.cpp` | 201 | PluginASTAction、参数解析、注册 "ConcurrentRV" |
| `plugin/include/cxx/CXXCodeRefactorASTConsumer.h/.cpp` | 87/485 | consumer：matcher 注册总表、TopLevelDecl 驱动 |
| `plugin/include/cxx/CXXCodeRefactorMatcher.h` | 232 | matcher 回调类声明（handler 全集） |
| `plugin/src/cxx/CXXCodeRefactorMatcher.cpp` | 2125 | run() 分发、check\* 过滤、守卫、IKOS、filter |
| `plugin/include/cxx/CXXAstTransform.h` | 253 | 变换类声明 |
| `plugin/src/cxx/CXXAstTransForm.cpp` | 6277 | 全部 Transform\*/Create\*/Insert\* 实现 |
| `plugin/include/cxx/TreeTransform-15.h` | 15058 | LLVM15 TreeTransform 适配（vendored） |
| `antlr/include/pointcut.h` | 893 | aspect 数据模型 |
| `antlr/src/aspectVistor.cpp` | 451 | visitor 构建 Env |
| `cmop-rv/.../pattern/CPattern.java` | 1489 | 监视器代码生成器（PATTERNTRACK+SPD+RaceHB） |
| `cmop-rv/.../combinedaspect/CombinedAspect.java` | 478 | .ah aspect 生成 |
| `cmop-rv/.../c/rvc/Main.java` | 492 | rv-monitor -c 主流程 |
| `runtime/pattern_runtime.c/.h` | 289/84 | PATTERNTRACK 独立参考实现（严格独立性版） |
| `runtime/concurrent_runtime.cc/.h` | 30/27 | `__concurrent_*` 观测桩 |
| `mop/crv_default.mop` | 30 | 内置脚手架规约 |

## 附录 B：模式 × 组件矩阵

| 组件 | -frv=mop（非并发） | -frv=mop -frv-concurrent | -frv-deadlock | -frv-datarace |
|---|---|---|---|---|
| Java 管线（cmop/rv-monitor/libaspect） | ✔ | ✔ | ✔（crv_default.mop） | ✔（crv_default.mop） |
| patchRVSignatures（tid 补丁） | ✘ | ✔ | ✔ | ✔ |
| 插件 -concurrent（conc-ptm/ptc/ptt/guard） | ✘ | ✔ | ✔ | ✔ |
| 插件 conc-mem-\*（内存访问） | ✘ | ✘ | ✘ | ✔ |
| main 注入 `__rvc_concurrent_init` | ✘ | ✔ | ✔ | ✔ |
| main 注入 `__RVC_set_deadlock` | ✘ | ✘ | ✔ | ✘ |
| main 注入 `__RVC_set_datarace` | ✘ | ✘ | ✘ | ✔ |
| 运行时 PATTERNTRACK | ✔（朴素序） | ✔（预测） | ✔（空模式无影响） | ✔ |
| 运行时 SPD-Online | 休眠 | 休眠 | **激活** | 休眠 |
| 运行时 RaceHB | 休眠 | 休眠 | 休眠 | **激活** |
| aspect 切点插桩（args/result/deref/…） | ✔ | ✔ | （aspect 为脚手架，被硬编码 matcher 取代语义） | 同左 |
