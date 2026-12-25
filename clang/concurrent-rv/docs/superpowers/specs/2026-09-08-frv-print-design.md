# 设计：`-frv-print` 参数（导出插桩后 `.i` 文件）

日期：2026-09-08
状态：已批准（方案 A）

## 1. 背景与动机

concurrent-rv 的插桩发生在 cc1 进程内：ConcurrentRV 插件用 TreeTransform 在内存中改写
AST 后直接继续编译，driver 侧看不到插桩后的源码，无法事后导出。

插件其实已有导出能力：`-print` 参数（`plugin/src/main.cpp:64` 解析，`printSource` →
`CXXCodeRefactorMatcher::print()`，`plugin/src/cxx/CXXCodeRefactorMatcher.cpp:1041`）在
`onEndOfTranslationUnit` 时用 StmtPrinter 把插桩后的 TU 导出到**源文件同目录**的
`<base>_instrumentation.i`。但 driver 层没有对应的一等参数，目前只能用
`-fplugin-arg-ConcurrentRV-print` 间接触发，用户不可发现、不参与 unused 告警。

姊妹插件 memsafe（KnitC）已有一等参数先例：`-fmemsafe-print`（`Options.td:1229`，
`Clang.cpp:7077` 转发 `-plugin-arg-KnitC -print`）。本设计为 `-frv` 家族补齐对称参数。

动机场景：配合 `-frv-ikos` 剪枝，直接对比"开/关剪枝"两种配置下的插桩数量，
量化静态分析减少的运行时检查开销。

## 2. 设计

### 2.1 Driver 层（仅两处代码改动，插件零改动）

**`clang/include/clang/Driver/Options.td`** — 在 `frv_ikos`（L1247）之后新增：

```tablegen
def frv_print : Flag<["-"], "frv-print">, Group<f_Group>, Flags<[CoreOption]>,
    HelpText<"Emit the instrumented source as <base>_instrumentation.i (concurrent-rv; debug aid)">;
```

**`clang/lib/Driver/ToolChains/Clang.cpp`**（RV 块，L7085 起）：

1. 读取并 claim：
   ```cpp
   bool RVPrint = Args.hasArg(options::OPT_frv_print);
   ```
   把 `options::OPT_frv_print` 加入 L7091 的 `Args.filtered(...)` claim 列表。
2. unused 告警（在 L7099 `-frv-ikos` 告警旁）：
   ```cpp
   if (RVPrint && !(RV || RVDeadlock || RVDataRace))
     D.getDiags().Report(diag::warn_drv_unused_argument) << "-frv-print";
   ```
   注意条件比 `-frv-ikos` 的 `!RV` 宽：deadlock/datarace 模式下插件同样加载，
   导出插桩源码同样有意义。
3. 转发（插件参数块 `if (!TmpDir.empty())` 内，与 `-deadlock`/`-datarace` 转发同级）：
   ```cpp
   if (RVPrint) {
     CmdArgs.push_back("-plugin-arg-ConcurrentRV");
     CmdArgs.push_back("-print");
   }
   ```

### 2.2 不做的事（YAGNI）

- **不加 `-fno-rv-print`**：`-print` 默认关、纯 opt-in，negation 没有可覆盖的默认值
  （`-frv-deadlock`/`-frv-datarace` 同样没有 negation）。
- **不支持指定输出路径**（`-frv-print=<path>`）：沿用插件现有行为，输出固定为源文件
  同目录的 `<base>_instrumentation.i`。需要时再加。
- **不改插件**：`-print` 的解析与导出逻辑原样复用。

### 2.3 已知限制（文档必须写明）

StmtPrinter 按 AST 深度递归，深嵌套大函数（如 Phoenix MapReduceScheduler.c +
`-frv-datarace`）可能栈溢出 SIGSEGV——这正是 `-print` 在插件层默认关的原因
（`plugin/src/main.cpp:148` 注释）。`-frv-print` 是调试辅助，不影响插桩本体
（插桩是内存 AST 改写，不依赖导出）。

## 3. 文档更新

- **`README.md`**：
  - flag 总览（L13 附近）与 usage 行（L127）、可选参数列表（L134）加 `-frv-print`；
  - debug 输出说明：输出路径与命名、与 `-frv-ikos` 配合统计插桩数量的用法、
    深嵌套栈溢出警告。
- **`docs/concurrent-rv-design.md`**：
  - L71 `Options.td` 文件表、L170 插件参数转发清单加 `-frv-print` → `-print` 映射。

## 4. 测试计划（`test/IKOStest/`，overrun_st.c）

前置：重编 clang（driver 改动生效）：
```bash
cmake --build /home/yjq/LLVM/TrustC/llvm-project/build --target clang
```

```bash
cd /home/yjq/LLVM/TrustC/llvm-project/clang/concurrent-rv/test/IKOStest
CLANG=/home/yjq/LLVM/TrustC/llvm-project/build/bin/clang

# 无剪枝
$CLANG -frv=bound.mop -frv-print overrun_st.c -o t_noikos
mv overrun_st_instrumentation.i st_noikos_dump.i

# IKOS 剪枝
$CLANG -frv=bound.mop -frv-ikos -frv-print overrun_st.c -o t_ikos
mv overrun_st_instrumentation.i st_ikos_dump.i

# 统计调用点（调用在函数体内有缩进，顶层声明顶格，故此模式只数调用）
grep -cE '^\s+__RVC_Array_(newarray|array)\(' st_noikos_dump.i   # 预期 16
grep -cE '^\s+__RVC_Array_(newarray|array)\(' st_ikos_dump.i     # 预期 7
```

预期（与已检入的 `st_without_ikos.i`/`st_with_ikos.i` 基线一致）：
- 无 `-frv-ikos`：16 处调用（4× `newarray` + 12× `array`）；
- 带 `-frv-ikos`：7 处（4× `newarray` + 3× `array`），剪枝率 16→7（-56%）。

两次运行输出文件同名，第一次导出后必须 `mv` 保存再跑第二次。

结果（实测数字）回填 README 的 `-frv-ikos` 章节。

## 5. 验收标准

1. `clang -frv=bound.mop -frv-print overrun_st.c -o t` 生成
   `overrun_st_instrumentation.i`，内容为插桩后源码（含 `__RVC_` 调用）；
2. `clang -frv-print x.c`（无任何 `-frv*` 属性标志）产生 unused 告警，不崩溃；
3. 插桩数量差 16 → 7 复现，实测数字写入 README；
4. README.md 与 docs/concurrent-rv-design.md 均更新；
5. 不带 `-frv-print` 的常规编译行为不变（无回归）。
