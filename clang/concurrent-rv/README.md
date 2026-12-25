# Concurrent Runtime Verification for TrustC Clang

This directory contains the concurrent runtime verification (RV) integration for TrustC's clang compiler. It enables user-defined runtime property monitoring with predictive concurrent detection for data races and other concurrency bugs.

## Overview

Concurrent RV extends clang with these flags:

- `-frv=<property.mop>` - Instrument code to monitor a user-defined property specified in a `.mop` file (custom monitoring)
- `-frv-deadlock` - Enable the built-in **deadlock** detector (SPD-Online, size-2 lock-cycle prediction). Works standalone — no `.mop` needed.
- `-frv-datarace` - Enable the built-in **data-race** detector (RaceHB vector clocks). Works standalone — no `.mop` needed.
- `-frv-concurrent` - For a custom `.mop` property, monitor it predictively with vector clocks across threads. (No longer auto-enables the deadlock/datarace detectors — use `-frv-deadlock`/`-frv-datarace` for those.)
- `-frv-ikos` / `-frv-ikos-report=<json>` - **IKOS-guided pruning**: array accesses IKOS proves safe skip instrumentation (only with `-frv=<mop>`). `-frv-ikos` runs IKOS once per translation unit; `-frv-ikos-report` consumes a pre-computed **whole-program** report instead (produced by `crv-scan --ikos`). See [IKOS-guided instrumentation pruning](#ikos-guided-instrumentation-pruning--frv-ikos).
- `-frv-print` - Dump the instrumented source to `<base>_instrumentation.i` next to the input file (debug aid; works with any monitoring mode)
- `-frv-aspect-dir=<dir>` - Project mode: reuse a pre-generated aspect dir instead of running the cmop/rv-monitor pipeline per file (used by the cmake/make wrappers below)

`-frv=<mop>` (custom property), `-frv-deadlock`, and `-frv-datarace` are **three independent monitoring modes** — any combination can be enabled at once, and each is decoupled from the others. The two built-in detectors need **no** `.mop`; when neither `-frv=<mop>` nor a custom property is given, a built-in default property (`crv_default.mop`) drives the cmop → rv-monitor pipeline to generate the detector monitor.

The system processes `.mop` specification files through the [JavaMOP](https://github.com/runtimeverification/java-mop) toolchain (cmop → rv-monitor) to generate monitoring code, then compiles and links it with your program. Single files use `clang -frv=...` directly; cmake/make projects use the bundled wrappers (shared aspect — cmop/rv-monitor run once for the whole project, not per file).

## Quick Reference

Most-used commands (full details in the sections below):

| Task | Command |
|------|---------|
| Custom property (any) | `clang -frv=prop.mop src.c -o out` |
| Custom property, skip provably-safe accesses | `clang -frv=prop.mop -frv-ikos src.c -o out` |
| Dump instrumented source | `clang -frv=prop.mop -frv-print src.c -o out` (writes `src_instrumentation.i`) |
| Deadlock detection only | `clang -frv-deadlock src.c -o out -lpthread` |
| Data-race detection only | `clang -frv-datarace src.c -o out -lpthread` |
| Custom + deadlock + race | `clang -frv=prop.mop -frv-deadlock -frv-datarace src.c -o out -lpthread` |
| Object file only | `clang [-frv=prop.mop] [-frv-deadlock] [-frv-datarace] src.c -c -o src.o` |
| C++ source | replace `clang` with `clang++` (keep the `-frv*` flags) |
| Multi-file (cmake) | `RV_MOP=/abs/prop.mop RV_DATARACE=1 cmake -C "$(clang --print-resource-dir)/cmake/ConcurrentRV.cmake" -DCMAKE_C_COMPILER=clang -B build -S .` → `cmake --build build` |
| Multi-file (make) | `RV_MOP=/abs/prop.mop crv-scan make` — transparent `CC`/`CXX` wrapper, project CFLAGS untouched |
| Multi-file + ikos 剪桩（逐 TU） | `RV_IKOS=1`（cmake 也可 `-DRV_IKOS=ON`），**串行构建**（make `-j1` / `cmake --build build -- -j1`）；实测用法见 [真实项目 ±ikos](#真实项目整个-c-项目--ikos-对比用法pigz--redis-实测) |
| Multi-file + ikos 剪桩（整程序，推荐） | `RV_MOP=/abs/prop.mop crv-scan --ikos make -j8` — one IKOS run per executable, rooted at the real `main`, parallel-safe. See [Whole-program pruning](#whole-program-pruning-crv-scan---ikos) |
| Bootstrap (autotools) | `crv-scan ./configure` — runs configure with the plain clang toolchain (no instrumentation) |
| Keep instrumented sources | add `--print` (or `RV_PRINT=1`) — writes `<base>_instrumentation.i` next to every source |
| Site count | each instrumented `crv-scan` run ends with `crv-scan: instrumentation sites: N` (`RV_COUNT=0` disables) |
| Multi-file (manual / other) | pre-gen aspect once → per-file `-frv-aspect-dir` → `clang++ <objs> libaspect.a librv_monitor.a -lpthread` (see [Manual multi-file projects](#manual-multi-file-projects-without-the-wrappers)) |

Notes:
- `-frv-deadlock` and `-frv-datarace` are **standalone** (no `-frv=<mop>` required) and **imply concurrent mode** (they add the `pthread_t tid` instrumentation and link pthread automatically). `-frv=<mop>` (custom property) is optional and can be freely combined with either or both detectors.
- `-frv-concurrent` is only meaningful together with `-frv=<mop>` (predictive monitoring of that custom property). It does **not** enable the deadlock/datarace detectors — add `-frv-deadlock`/`-frv-datarace` for those.
- `-frv-ikos` / `-frv-ikos-report=<json>` require `-frv=<mop>` (ignored with a warning otherwise) and an `ikos` executable installed next to clang, on PATH, or at `CLANG_RV_IKOS`. The detectors don't target array accesses, so there is nothing to prune for them. `-frv-ikos` works per-TU (no-`main` TUs get entry points extracted automatically) but needs `-j1`; `-frv-ikos-report` skips the per-TU analysis entirely and just feeds the plugin a pre-computed report — use it via `crv-scan --ikos`.
- `-frv-print` requires at least one monitoring mode (`-frv=<mop>` / `-frv-deadlock` / `-frv-datarace`; unused warning otherwise). The dump is a debug artifact — the source printer recurses on AST depth and can overflow the stack on very large, deeply nested functions, which is why it is off by default.
- Concurrent programs need `-lpthread`; a **manual** link needs `clang++` (or `-lstdc++`) because the generated monitor is C++.
- Intermediate files (monitor source, aspect, `libaspect.a`) land in `./<mop-name>aspect/` in the cwd — e.g. `prop.mop` → `./propaspect/`; the standalone detectors use `./crv_defaultaspect/`.

## Building

TrustC is an LLVM/clang fork. You build it like a normal LLVM+clang tree, plus one flag (`-DCLANG_BUILD_CONCURRENT_RV=ON`) that compiles the concurrent-RV component and auto-builds the cmop/rv-monitor Java tools. Run all commands from the `llvm-project` root.

### Prerequisites

- A working C/C++ compiler (system `gcc`/`g++` is fine — it bootstraps the build).
- `cmake` ≥ 3.13 and GNU `make` (or `ninja`).
- **JDK 8** and **Maven 3.6+** on PATH — required by `CLANG_BUILD_CONCURRENT_RV=ON` to auto-build cmop/rv-monitor. Network access is needed on the first build (Maven downloads deps). Details in [Prerequisites: cmop and rv-monitor](#prerequisites-cmop-and-rv-monitor).

### 1. Configure (once)

```bash
cmake -S /path/to/llvm-project/llvm -B /path/to/llvm-project/build \
    -DCMAKE_BUILD_TYPE=Debug \
    -DLLVM_ENABLE_PROJECTS=clang \
    -DLLVM_TARGETS_TO_BUILD=X86 \
    -DLLVM_ENABLE_ASSERTIONS=ON \
    -DCLANG_BUILD_CONCURRENT_RV=ON
```

Flag notes:
- `-DLLVM_ENABLE_PROJECTS=clang` — build LLVM + clang (the TrustC core).
- `-DLLVM_TARGETS_TO_BUILD=X86` — only the X86 backend (saves time; add more architectures if needed).
- `-DCMAKE_BUILD_TYPE=Debug` — debuggable build; use `Release` for a faster/smaller toolchain.
- `-DLLVM_ENABLE_ASSERTIONS=ON` — enables assertions (useful while debugging the plugin; turn off for a production toolchain).
- `-DCLANG_BUILD_CONCURRENT_RV=ON` — **TrustC-specific**: compiles `clang/concurrent-rv/` and auto-builds cmop/rv-monitor into the clang resource dir.

### 2. Build

```bash
cmake --build /path/to/llvm-project/build -j$(nproc)                 # full build (slow)
cmake --build /path/to/llvm-project/build --target clang -j$(nproc)  # just clang (faster, usually enough)
```

Incremental rebuilds after editing source run the same command again. The build produces, in `build/`:
- `bin/clang` — the TrustC clang (with `-frv` support).
- `lib/libConcurrentRV.so` — the instrumentation plugin.
- `lib/librv_monitor.a` — the runtime monitoring library.
- `lib/libantlr4_runtime.a` — the ANTLR runtime for aspect parsing.

### 3. Install the runtime into clang's resource dir

So `clang -frv` finds the plugin / monitor / wrappers with no PATH setup:

```bash
cmake --build /path/to/llvm-project/build --target concurrent-rv-install
```

This copies `libConcurrentRV.so`, `librv_monitor.a`, `ConcurrentRV.cmake`, `crv-scan`, `crv-cc`, `crv-c++`, `crv-ikos-merge.py`, and the built-in `concurrent-rv/mop/crv_default.mop` (used by `-frv-deadlock`/`-frv-datarace` when no user `.mop` is given) into `build/lib/clang/<version>/`.

> Use the clang from `build/bin/clang`. A full `cmake --build build --target install` to `/usr/local` is optional and may overwrite a system clang. Both the build-tree clang and an *installed* clang are self-contained: the `install` rules copy the same set (including `cmop-rv/`) into `<prefix>/lib/clang/<version>/`, so an installed clang also needs no env vars — as long as it was installed *after* `cmop`/`rv-monitor` were built. `install` additionally drops the project wrappers (`crv-scan`, `crv-cc`, `crv-c++`) into `<prefix>/bin` (on PATH); `crv-ikos-merge.py` stays in the resource dir (it is `crv-scan`'s internal helper).

## Prerequisites: cmop and rv-monitor

The Java tools **cmop** and **rv-monitor** (the JavaMOP toolchain) are **vendored under `clang/concurrent-rv/cmop-rv/`** and **built automatically** as part of the LLVM/clang build (when `CLANG_BUILD_CONCURRENT_RV=ON`). They are installed into the clang resource dir, so `clang -frv` finds them with **no PATH/env setup**.

### Build requirements (for the auto-build)
- **JDK 8** on PATH — rv-monitor uses JAXB, which was removed in Java 11+. If `/usr/bin/java` is Java 11+, put Java 8 earlier in PATH (e.g. `export PATH=/path/to/jdk8/bin:$PATH`).
- **Maven 3.6+** on PATH.
- Network access on first build (Maven downloads Java dependencies).

When `java` or `mvn` is missing, the build prints a warning and skips cmop/rv-monitor; then use the manual fallback below.

### Manual fallback (only if the auto-build was skipped)
```bash
cd clang/concurrent-rv/cmop-rv/cmop       && mvn -Dmaven.test.skip=true package
# rv-monitor：使用 -DskipTests，而不是 -Dmaven.test.skip=true —— logicrepository 会附加一个 
# test-jar，而 plugins_logicrepository（cfg）依赖它；跳过测试编译会丢弃它，随后 Maven 在从远程
# 快照仓库获取它时会失败。
# 也不要传 -DskipDocs：rv-monitor 依赖 docs 构件，而该构件只有在那个 profile 激活时才会加入 reactor。
cd clang/concurrent-rv/cmop-rv/rv-monitor && mvn -DskipTests package
# Point clang at them (or put on PATH):
export CLANG_RV_CMOP=<build>/lib/clang/<ver>/cmop-rv/cmop/bin/cmop
export CLANG_RV_RV_MONITOR=<build>/lib/clang/<ver>/cmop-rv/rv-monitor/target/release/rv-monitor/bin/rv-monitor
```

The driver lookup order is: `CLANG_RV_CMOP`/`CLANG_RV_RV_MONITOR` env → resource-dir auto-install → PATH. If none is found:
```
error: invalid value '-frv' in 'cmop/rv-monitor not found; set CLANG_RV_CMOP/CLANG_RV_RV_MONITOR or install them on PATH'
```

## Usage

### Basic Syntax

```bash
clang [-frv=<property.mop>] [-frv-deadlock] [-frv-datarace] [-frv-concurrent] [-frv-ikos] [-frv-ikos-report=<json>] [-frv-print] source.c -o output [other flags]
```

- `-frv=<property.mop>` - Path to the custom property specification file (optional).
- `-frv-deadlock` - Enable the built-in deadlock detector (SPD-Online).
- `-frv-datarace` - Enable the built-in data-race detector (RaceHB).
- `-frv-concurrent` - For a custom `.mop`, monitor it predictively across threads (optional; only with `-frv=<mop>`).
- `-frv-ikos` - Pre-run IKOS buffer-overflow analysis (per TU) and skip instrumentation on provably-safe array accesses (optional; only with `-frv=<mop>`).
- `-frv-ikos-report=<json>` - Skip the per-TU IKOS run; use a pre-computed whole-program report instead (optional; only with `-frv=<mop>`; produced by `crv-scan --ikos`).
- `-frv-print` - Emit the instrumented source as `<base>_instrumentation.i` next to the input (optional; any monitoring mode).

Any combination of the three monitoring modes (`-frv=<mop>`, `-frv-deadlock`, `-frv-datarace`) can be used together; they are independent. At least one must be given. The two detectors do **not** need a `.mop`.

### Example 1: Non-Concurrent Monitoring

Monitor an assertion property (no concurrency):

```bash
# NullCheck.mop: ensure alloc_buf() returns non-NULL
clang -frv=NullCheck.mop test.c -o test_assert
./test_assert
# Output: monitoring events, @match handlers execute
```

### IKOS-guided instrumentation pruning (`-frv-ikos`)

Runtime checks at array accesses that a static analyzer can **prove** in-bounds are pure overhead. `-frv-ikos` pre-runs the IKOS abstract-interpretation analyzer (buffer-overflow checkers only, `-a=boa`) before instrumentation and tells the ConcurrentRV plugin to skip every array access on a line IKOS proved **safe**. Only accesses IKOS reports as erroneous/unknown keep their runtime checks — the verdicts stay (runtime double-checks what static analysis flags), the redundancy goes.

```bash
clang -frv=Array.mop -frv-ikos test.c -o test_pruned
# ConcurrentRV: IKOS result loaded — 14 provably-safe line(s) will skip instrumentation
```

Measured on `test/IKOStest/overrun_st.c` (`bound.mop`), dump via `-frv-print`:
`__RVC_Array_*` call sites drop from **16** (4× `newarray` + 12× `array`) without
the flag to **7** (4× `newarray` + 3× `array`) with it — 9 provably-safe checks
pruned (−56%). Compare `st_without_ikos.i` vs `st_with_ikos.i` in that directory.

What happens under the hood:

1. After the cmop → rv-monitor → libaspect pipeline, the driver runs
   `ikos --rm-db -q -a=boa --format=json --status-filter=safe,error,warning --report-file=<aspectdir>/ikos_result.json -I <aspectdir> <source.c>`
   and passes the result to the plugin via `-plugin-arg-ConcurrentRV -ikos=<json>`.
2. **Entry points**（项目模式关键）：ikos 只分析从入口可达的函数，默认入口是 `main` —— 没有 `main` 的 TU（项目里几乎所有文件）会直接报错。driver 先用自身跑
   `clang -fsyntax-only -Xclang -ast-dump=json` 提取本 TU 内有定义的函数名（过滤 `__` 开头的 glibc inline），以 `ikos -e f1,f2,...` 传入；同时把本编译单元的 `-I/-D/-U/-std` 转发给 ikos（redis 这类源码需要 `-I deps/lua` 才能编译）。提取失败则退回默认 `main` 入口。
3. The plugin parses the JSON report (`files` / `statements` / `reports`), and collects the (file, line) pairs whose buffer-overflow checks (`BUFFER_OVERFLOW_GETS`/`BUFFER_OVERFLOW`) have status `ok`. Line identity is matched by file **UniqueID (device+inode)**, so relative/absolute path spellings don't matter.
4. At instrumentation time, array-subscript joinpoints (`ud(arraySubscriptExpr())`, deref pointcuts, and the concurrent memory-access path) on a proven-safe line are skipped; everything else is instrumented as usual.

Semantics and safety properties:

- **Conservative**: only lines IKOS explicitly marks safe are skipped. Error/warning/unknown lines always keep instrumentation, so no runtime verdict can be lost. External-input-dependent indices (`scanf` etc.) analyze to top and are never pruned.
- **Failure modes**: `ikos` not found (`CLANG_RV_IKOS`, `<clang-bin-dir>/ikos`, PATH) → driver error（构建停止）; **analysis failure → warning + 该 TU 全插桩**（不中断整个项目构建，stderr 会打 `falling back to full instrumentation`）; malformed JSON at the plugin → warning + full instrumentation.
- **Composability**: works with `-frv-concurrent`; meaningless without `-frv=<mop>` (warning) and not applicable to `-frv-deadlock`/`-frv-datarace` (they don't target array accesses). In project mode (`-frv-aspect-dir`), the analysis still runs per compile and refreshes `<aspectdir>/ikos_result.json`.
- Requires the IKOS analyzer built and installed next to clang or on PATH — see the `ikos/` directory at the repo root (standalone build instructions in the top-level README).

Measured effect on `test/IKOStest/overrun_st.c` with `bound.mop` (12 array accesses, 3 real overflows): runtime `__RVC_Array_array` call sites drop **12 → 3** (−75%), while all 3 overflow alerts are preserved.

### Whole-program pruning (`crv-scan --ikos`)

逐 TU 的 `-frv-ikos` 有两个硬伤：**每个源文件跑一遍 IKOS**（pigz 13 个 TU 约 64s，还被迫 `-j1`），以及**入口点要靠 `-ast-dump` 猜**（IKOS 只分析从入口可达的函数，而项目里绝大多数 TU 没有 `main`）。

`crv-scan --ikos make` 改成对**整个可执行文件**做一次分析，贴齐 `ikos-scan` 的思路：

1. **Pass A（分析）**：以 `CC/CXX/LD=ikos-scan-cc/c++` 重新构建项目。除了真实二进制，ikos-scan 还会给每个可执行文件产出**链接后的整程序 bitcode** `<exe>.bc`（靠每个 `.o` 的 `.llvm_bc` ELF section 累积、再 `llvm-link`），并写下 `<exe>.ikosbin` 标记。随后对每个 `<exe>.bc` 跑**一次** `ikos -a=boa --format=json`，入口就是真正的 `main`。
2. `crv-ikos-merge.py`（`crv-scan` 的内部 helper）把各可执行文件的报告合并、过滤成一份项目级报告——只保留证明安全的 buffer-overflow 事实。
3. **Pass B（插桩）**：`crv-scan --mop=... make` 带 `RV_IKOS_REPORT=<json>` 重建；driver **完全跳过**逐 TU 的 IKOS 调用，只把报告转给插件。

插件的匹配键是 **(device, inode, line)**（不是文件名），所以整程序报告天然对齐，加载器一行都没改。

```bash
cd <项目目录>
crv-scan --mop=/abs/prop.mop --ikos make -j8   # 整程序剪桩
crv-scan --no-instrument make -j8              # 基准（不插桩）
crv-scan --mop=/abs/prop.mop make -j8          # 全插桩
```

比逐 TU 强在哪：每个可执行文件只跑一次 IKOS 且**可 `-j8` 并行**（不再有 per-TU db/json 竞争）；入口是真正的 `main`；跨 TU / 内联，精度更高。

代价与边界：

- **构建两遍**（Pass A 分析 + Pass B 插桩）。
- 只有**被链接进可执行文件**的代码会被分析：没链接的库成员、从未被调用的函数不产生"安全"事实 → 保持全插桩（保守、安全）。
- Pass A 与 Pass B 都保留项目自带的 `-D/-I`（`crv-scan` 不替换 CFLAGS），两遍预处理一致。
- 纯静态库项目（不产出可执行文件）没有 `.bc`，无法剪桩。

统计与 `.i`：每个模式跑完打印插桩点总数——**只数 `__RVC_Array_array`（越界检查本体）**，不数 `darray`/`newarray` 等注册类调用（它们约是检查数的 3 倍且 IKOS 剪桩从不针对），`RV_COUNT=0` 关闭；`RV_PRINT=1` 让 `rv`/`ikos` 的每个 TU 留下 `<base>_instrumentation.i`，两份对比即可看出剪了哪些行。

实测（`ikos/test-for-TrustC/RealCode/`，`bound.mop`；口径 = `__RVC_Array_array` 调用数）：

| 项目 | rv（全插桩） | ikos（剪桩） | 减幅 |
|---|---|---|---|
| demo | 17 | 13 | −23.5% |
| bzip2-1.0.8 | 1494 | 1264 | −15.4% |

### 真实项目：整个 C 项目 ±ikos 对比用法（pigz / redis 实测）

以 `test/IKOStest/` 下的 pigz（gzip 压缩器）和 redis 为例。前置条件（两种方式都要）：

```bash
# build/bin 里是插桩版 clang/clang++/ikos；JDK8 供 cmop/rv-monitor 使用
export PATH="/path/to/llvm-project/build/bin:/path/to/jdk1.8/bin:$PATH"
```

**make 项目（pigz、redis 都是）：**

```bash
cd .../test/IKOStest/pigz          # redis 同理：cd .../test/IKOStest/redis
rm -f *.o pigz unpigz && rm -rf crv-aspect     # 清旧产物 + 旧 aspect（redis 用 make clean）

# ① 不用 ikos —— 全插桩基准
crv-scan --mop="$PWD/../bound.mop" make -j8

# ② 用 ikos 减冗余插桩
rm -f *.o pigz unpigz && rm -rf crv-aspect
RV_IKOS=1 crv-scan --mop="$PWD/../bound.mop" make -j1
```

**cmake 项目等价用法**：`RV_MOP=... RV_IKOS=1 cmake -C "$(clang --print-resource-dir)/cmake/ConcurrentRV.cmake" -DCMAKE_C_COMPILER=clang -B build -S . && cmake --build build -- -j1`（`RV_IKOS=1` 也可用 `-DRV_IKOS=ON`）。

关键要点：

- **ikos 变体必须串行构建（`-j1`）**：项目模式每个 TU 都会重写共享的 `crv-aspect/ikos_result.json`，并行构建时各 TU 互相覆盖。UniqueID+行号匹配保证**不会错剪**，但会少剪或回退全插桩，污染对比数据。基准变体可以放心 `-j8`。
- ikos 变体的额外编译耗时 = 每 TU 一遍 `ikos -a=boa`（pigz 13 个 TU 约 64s）。无 `main` 的 TU 由 driver 自动提取函数名传 `-e`，无需任何配置。
- **数插桩点**（`.o` 里必须数重定位，`objdump -d` 在可重定位对象上把 call 标成局部符号数不到）：

```bash
for f in $(find . -name '*.o' -not -path '*/crv-aspect/*'); do objdump -r $f; done \
  | grep -o '__RVC_Array_[a-z]*' | sort | uniq -c
# pigz + bound.mop 实测：基准 519 array + 45 newarray = 564；
#                      RV_IKOS=1 → 362 array（−30.3%）+ 45（newarray 记录数组声明，不剪）
```

- ikos 剪桩还有消假阳性的副作用：IKOS 知道 `malloc` 的大小，而 `bound.mop` 只注册栈数组（堆指针在 `Arraymap` 里默认 0），基准版会把堆访问全报出来；ikos 版把证明安全的堆访问剪掉后，pigz 上的 ~20 条假阳性报告全部消失。
- **运行被监控程序注意线程安全**：不带 `-frv-concurrent` 时监控器是单线程版（如 `bound.mop` 的 `Arraymap` 是无锁 `unordered_map`）。多线程目标程序（pigz 默认多线程）会与之竞争——实测输出损坏；用 `./pigz -p 1 ...` 单线程运行，或改用 `-frv-concurrent`（`RV_CONCURRENT=1`）获得线程安全监控。

```bash
./pigz -p 1 -k something.tar          # 越界会打印 Array out of bounds at pigz.c:行:列
./unpigz -p 1 -c something.tar.gz | cmp - something.tar
```

### Example 2: Data Race Detection (`-frv-datarace`)

Detect unsynchronized conflicting accesses with the built-in RaceHB vector-clock detector — no `.mop` needed:

```bash
# test.c: two threads write a shared global without a lock
clang -frv-datarace test.c -o test_race -lpthread
./test_race
# Output:
# [RVC] Concurrent monitoring initialized
# ======================================
# [RVC] DATA RACE DETECTED
#   Address: 0x...
#   Current thread 2 performs WRITE
#   Conflicting with thread 1 at epoch (1, 1)
#   Location: test.c:8:5
# ======================================
```

The detector uses vector clocks to predict data races **before** they corrupt memory, reporting the exact conflicting access location. To run the detector alongside a custom property, add both: `clang -frv=prop.mop -frv-datarace ...`.

### Compiling to an object file (`.o`)

Add `-c` to emit an instrumented object instead of a finished executable (handy in larger builds, or to inspect instrumentation without linking):

```bash
clang [-frv=prop.mop] [-frv-deadlock] [-frv-datarace] src.c -c -o src.o
```

Intermediate files land in `./<mop-name>aspect/` in the cwd (see Troubleshooting).

### Linking requirements

- **pthread programs**: add `-lpthread`. The monitor itself is linked automatically; this flag only covers the `pthread_*` calls in *your* code.
- **C++ runtime**: the generated monitor (`libaspect.a`) is C++, so the C++ runtime must be linked. The `-frv` single-file driver adds it for you; for a **manual** link (e.g. multi-file without the wrappers below) use `clang++`, or add `-lstdc++` to a `clang`/`gcc` link line.

### C and C++ sources

`-frv` works on both `.c` and `.cpp`/`.cc`. For C++ sources compile with `clang++` (or `clang -x c++`); the instrumentation and generated monitor are identical to the C case.

### Deadlock prediction (`-frv-deadlock`, SPD-Online)

Deadlock prediction is enabled with `-frv-deadlock` — it is **standalone** (no `.mop` needed). The built-in SPD-Online monitor instruments `pthread_mutex_lock/unlock` (and C++ `mutex.lock/unlock`, `lock_guard`, `unique_lock`) and predicts size-2 lock-order cycles using vector clocks, soundly with respect to synchronization:

```bash
# dl.c: two threads acquire two mutexes in opposite orders
clang -frv-deadlock dl.c -o dl -lpthread
./dl   # prints: [SPDOnline] SYNC-PRESERVING DEADLOCK PREDICTED (size-2)
```

The prediction fires at the conflicting lock acquisition (the lock handler runs *before* `pthread_mutex_lock`), so it is reported before the program actually hangs. SPD-Online needs to observe the two threads' lock-orderings concurrently (a purely sequential run where one thread fully finishes before the other starts will not trigger it). Combine with the data-race detector or a custom property freely, e.g. `clang -frv=prop.mop -frv-deadlock -frv-datarace dl.c -o dl -lpthread`.

## Project-level usage

For multi-file projects, use **shared-aspect mode**: the aspect is pre-generated **once** (cmop/rv-monitor run a single time, not per file), every source file compiles with the `-frv*` flags + `-frv-aspect-dir=<dir>` reusing it, and the final executable links `libaspect.a` + `librv_monitor.a`. Both wrappers below work **without changing your project's build script**.

The three monitoring modes are controlled by these variables (both wrappers use the same names):

| Monitoring mode | cmake variable | make (crv-scan) env | Required? |
|-----------------|----------------|----------------------|-----------|
| Custom property | `RV_MOP=/abs/prop.mop` | `RV_MOP=/abs/prop.mop` | No (omit to use only the detectors) |
| Deadlock detection | `RV_DEADLOCK=ON` | `RV_DEADLOCK=1` | At least one of `RV_MOP`/`RV_DEADLOCK`/`RV_DATARACE` |
| Data-race detection | `RV_DATARACE=ON` | `RV_DATARACE=1` | (see above) |
| Predictive custom property | `RV_CONCURRENT=ON` | `RV_CONCURRENT=1` | No (only meaningful with `RV_MOP`) |
| IKOS 静态剪桩（逐 TU） | `RV_IKOS=ON` | `RV_IKOS=1` | No (per-TU 预跑 `ikos -a=boa`，跳过证明安全的数组访问插桩；每个 TU 重写 `<aspect-dir>/ikos_result.json`，精确剪桩请用 `-j 1` 构建) |
| IKOS 静态剪桩（整程序） | — | `crv-scan --mop=... --ikos make`（内部用 `RV_IKOS_REPORT=<json>`） | No (推荐；每个可执行文件跑一次 IKOS，可 `-j8`，见 [Whole-program pruning](#whole-program-pruning-crv-scan---ikos)) |

Any combination can be enabled. If neither `RV_MOP` nor a custom property is given but `RV_DEADLOCK` and/or `RV_DATARACE` is, the wrapper uses the built-in default property (`crv_default.mop`) to drive the cmop → rv-monitor pipeline — so the detectors work in project mode without a user `.mop`.

### cmake projects

Use the bundled initial-cache script `ConcurrentRV.cmake` (installed to `<resource-dir>/cmake/`). Variables may be passed as cmake `-D` options **or** as environment variables (the script reads `-D` first, then falls back to the env, so it works regardless of `-D`/`-C` order):

```bash
# Detectors only (no custom .mop) — uses the built-in default property:
RV_DATARACE=1 cmake -C $(clang --print-resource-dir)/cmake/ConcurrentRV.cmake \
    -DCMAKE_C_COMPILER=clang -B build -S .
cmake --build build

# Custom property + both detectors:
RV_MOP=/abs/prop.mop RV_DEADLOCK=ON RV_DATARACE=ON \
    cmake -C $(clang --print-resource-dir)/cmake/ConcurrentRV.cmake \
    -DCMAKE_C_COMPILER=clang -B build -S .
cmake --build build
```

Equivalent with `-D` (note: `-D` options must appear **before** `-C` on the command line, because cmake applies them in order): `-DRV_MOP=/abs/prop.mop -DRV_DATARACE=ON -DRV_DEADLOCK=ON -C .../ConcurrentRV.cmake`.

Other variables: `RV_ASPECT_DIR` (optional; defaults to `${CMAKE_BINARY_DIR}/crv-aspect`). Requires Java 8 + cmop/rv-monitor (auto-built into the resource dir; see Prerequisites).

### make projects

One wrapper, installed to `<prefix>/bin` (and `<resource-dir>/bin/`):
**`crv-scan`**, modelled on `ikos-scan`. It sets `CC`/`CXX` to the transparent
`crv-cc`/`crv-c++` wrappers and runs your command. It **never replaces**
`CFLAGS`/`CPPFLAGS`/`LDFLAGS`, so the project keeps its own `-O2/-I/-D/-std`.

```bash
crv-scan ./configure                             # bootstrap (plain clang, no instrumentation)
crv-scan --mop=/abs/prop.mop make                # full instrumentation
crv-scan --mop=/abs/prop.mop --ikos make -j8     # whole-program pruned build
crv-scan --datarace make                         # built-in detector, no .mop
crv-scan --no-instrument make                    # baseline (plain build)
```

`crv-cc` only **appends**: on a compile it adds `-frv... -frv-aspect-dir=...`;
on a link it adds `--whole-archive libaspect.a librv_monitor.a
--no-whole-archive -lpthread [-lstdc++]`. Compile+link invocations are split
into per-source compiles followed by an in-place link (static-library order is
preserved); `-E/-M/--version/-fsyntax-only` pass through untouched. The aspect
directory is generated lazily on first use (atomic lock, safe with `make -j`).

Options (the corresponding environment variables are still honoured):
`--mop=`/`RV_MOP`, `--concurrent`/`RV_CONCURRENT`, `--deadlock`/`RV_DEADLOCK`,
`--datarace`/`RV_DATARACE`, `--print`/`RV_PRINT`, `--gc`/`RV_GC`, `--ikos`,
`--no-instrument`, `--no-count`/`RV_COUNT=0`, `--debug`/`CRV_DEBUG=1`,
`--dry-run`/`CRV_DRY_RUN=1`. `RV_IKOS=1` (per-TU pruning) and
`RV_IKOS_REPORT=<json>` are still honoured by `crv-cc`.
**`EXTRA_CFLAGS` is rejected** — project flags are no longer dropped, so there
is nothing to add back.

`crv-scan` reports wall-clock phases on stderr as
`crv-scan: [time] <phase>: <sec>s`: `rv build` for a single pass, and
`pass A build` / `ikos analysis` / `pass B build` / `ikos total` for `--ikos`.
stdout carries only the instrumentation-site count.

> **`crv-make` / `crv-build` have been removed.** They were replaced by
> `crv-scan`; the old commands map as follows:
> `crv-scan make` = `crv-make`; `crv-scan --ikos make` =
> `crv-build RV_MODE=ikos`; `crv-scan --no-instrument make` =
> `crv-build RV_MODE=none`.

### Manual multi-file projects (without the wrappers)

If your build system is neither cmake nor make (or you want full control), the same shared-aspect workflow can be done by hand in three steps — cmop/rv-monitor run **once**, then every source file reuses the pre-generated aspect:

```bash
CLANG=clang
RESDIR=$($CLANG --print-resource-dir)
ASPECT=$PWD/crv-aspect
MOP=/abs/prop.mop         # omit if using only -frv-deadlock / -frv-datarace
# Build the -frv* flag set for the modes you want:
FRV="-frv=$MOP -frv-deadlock -frv-datarace"   # e.g. custom + both detectors
# Detectors-only (no .mop): FRV="-frv-deadlock -frv-datarace"

# 1) Pre-generate the aspect ONCE (compile a dummy; aspect is emitted into
#    $ASPECT/<prefix>aspect/ — driver names the dir from the .mop stem, or
#    crv_defaultaspect/ for the built-in default property)
PREFIX=$(basename "$MOP" .mop)   # use "crv_default" when MOP is unset
echo 'int main(void){return 0;}' > _dummy.c
$CLANG $FRV _dummy.c -c -o _dummy.o \
    && mv "$ASPECT/${PREFIX}aspect"/* "$ASPECT"/ 2>/dev/null \
    && rm -rf "$ASPECT/${PREFIX}aspect" _dummy.o _dummy.c

# 2) Compile each source file, reusing the pre-generated aspect (no per-file cmop/rv-monitor run)
$CLANG $FRV -frv-aspect-dir=$ASPECT a.c -c -o a.o
$CLANG $FRV -frv-aspect-dir=$ASPECT b.c -c -o b.o

# 3) Link: your objects + pre-generated libaspect.a + librv_monitor.a
clang++ a.o b.o $ASPECT/libaspect.a $RESDIR/librv_monitor.a -lpthread -o prog
```

`-frv-aspect-dir` skips the cmop/rv-monitor pipeline for every file after the first, so a 100-file project runs the Java tools exactly once. The final link uses `clang++` because `libaspect.a` is C++ (see [Linking requirements](#linking-requirements)). `-frv-concurrent` is optional (only with `-frv=<mop>`, for predictive monitoring of that property).

## .mop Syntax Essentials

A `.mop` file defines events and a temporal property over them.

### Structure

```mop
#include <stdio.h>

PropertyName(parameter_type) {
    // Event definitions
    event event_name before/after(parameters) :
              pointcut && [args(...) | result(...)] {
        // Optional: inline assertions
    }

    // Property specification
    ere: event_sequence_pattern
    // OR
    pattern: event_pattern

    // Handlers
    @match { /* executed when property holds */ }
    @violation { /* executed when property violated */ }
}
```

### Events

Events specify **what** to monitor, **when** (pointcut), and **which data** (args/result).

```mop
// Monitor pthread_mutex_lock call
event lock before(void* key) :
          call(% pthread_mutex_lock(...)) && args(key) {}

// Monitor pthread_mutex_unlock return
event unlock after(void* key) :
          call(% pthread_mutex_unlock(...)) && args(key) {}

// Monitor assignment to variable
event write before(void* key) :
          assign(key) {}

// Monitor function return value
event allocResult after(void* key) :
          call(% alloc_buf(...)) && result(key) {
    assert(key != NULL);  // Inline assertion
}

// Monitor program end
event endProg before() : endProgram() {}
```

**Supported pointcuts:**
- `call(% function_name(...))` - Function entry/exit
- `assign(variable)` - Assignment to variable
- `endProgram()` - Program termination

**Data extraction:**
- `args(param)` - Extract function arguments (e.g., mutex address)
- `result(param)` - Extract function return value

### Property Specification

Two formats:

**1. ere: (Regular Expressions over Events)**
```mop
ere: allocResult endProg  // Sequence: allocResult then endProg
ere: (Assignx Assigny)* endProg  // Repeated pattern then end
```

**2. pattern: (Finite State Machine)**
```mop
pattern: unlock write  // unlock followed by write
pattern: lock write unlock write  // Specific sequence
```

### Handlers

```mop
@match {
    // Property holds - do nothing or log success
    printf("Property satisfied\n");
}

@violation {
    // Property violated - report error
    printf("[VIOLATION] unlock -> write detected at loc=%s\n", loc);
    __RESET;  // Reset monitor state (continue monitoring)
}
```

Available variables in handlers:
- `loc` - Source location (file:line:column)
- Event parameters (e.g., `key` for mutex address)

### Example: Complete .mop

```mop
#include <stdio.h>

race_simple(void* key) {
    event lock before(void* key) :
              call(% pthread_mutex_lock(...)) && args(key) {}

    event unlock after(void* key) :
              call(% pthread_mutex_unlock(...)) && args(key) {}

    event write before(void* key) :
              assign(key) {}

    pattern: unlock write

    @violation {
        printf("[VIOLATION] unlock -> write detected (potential data race) at loc=%s\n", loc);
        __RESET;
    }
}
```

## Difference from -fmemsafe

TrustC's existing `-fmemsafe` flag provides **fixed** memory safety instrumentation for a specific property (null dereference, buffer overflow). Concurrent RV differs:

| Feature | `-fmemsafe` | `-frv` |
|---------|------------|--------|
| Properties | Fixed (memory-safety aspect) | User-defined (.mop files) + built-in deadlock/datarace detectors |
| Specification | Built-in | .mop syntax (events + temporal logic); `-frv-deadlock`/`-frv-datarace` need none |
| Concurrency | Non-concurrent | `-frv-deadlock` / `-frv-datarace` enable predictive deadlock/race detection |
| Extensibility | No | Yes - add new .mop files for new properties |

Use `-fmemsafe` for standard memory safety. Use `-frv=<mop>` for custom properties, and `-frv-deadlock`/`-frv-datarace` for built-in concurrency-bug detection.

## Troubleshooting

### Intermediate Files Directory

The driver creates `./<mop-name>aspect/` in the cwd (named after the `.mop` file stem) containing all intermediate files:

```bash
clang -frv=prop.mop a.c -o out
# Directory: ./propaspect/
#   - prop.rvm              # cmop output
#   - propMonitorAspect.ah  # rv-monitor aspect
#   - __RVC_prop_Monitor.h  # Generated monitor header
#   - __RVC_prop_Monitor.cc # Generated monitor source
#   - __RVC_prop_Monitor.o  # Compiled monitor object
#   - libaspect.a           # Compiled monitor library
```

Inspect these files to debug instrumentation issues or verify event extraction. Repeated builds with the same `.mop` reuse the same directory (files are overwritten in place).

### "ikos not found" / "ikos analysis failed" (`-frv-ikos`)

**Cause:** `ikos` is not found (not next to clang, not on PATH, `CLANG_RV_IKOS` unset) — a hard error. Or IKOS failed to analyze the source — since the entry-point/-I fix this is a **warning** and the affected TU simply gets full instrumentation (`clang: warning: -frv-ikos analysis failed (rc=N); falling back to full instrumentation`); check that the source compiles under plain clang with the same include paths.

**Solution:**
```bash
# Where is ikos? The standalone IKOS build installs it into <trustc>/build/bin
export PATH=/path/to/llvm-project/build/bin:$PATH
# or point at it explicitly:
export CLANG_RV_IKOS=/path/to/ikos

# Verify it analyzes your file (-e lists entry points; the driver extracts
# defined function names automatically for main-less TUs):
ikos -a=boa --format=json --status-filter=safe,error,warning yourfile.c
```

The JSON report consumed by the plugin is kept at `./<prefix>aspect/ikos_result.json` — inspect it to see which lines were judged safe (`kind` 21/22, `status` 0). If the plugin cannot parse it, it warns (`ConcurrentRV: failed to parse IKOS result ...`) and falls back to full instrumentation. Note the pruning message on success: `ConcurrentRV: IKOS result loaded — N provably-safe line(s) will skip instrumentation`.

### "cmop/rv-monitor not found"

**Cause:** Clang cannot locate the Java tools.

**Solution:**
```bash
# Verify tools are built
ls /path/to/cmop/target/cmop
ls /path/to/rv-monitor/target/rv-monitor

# Set environment variables
export CLANG_RV_CMOP=/path/to/cmop/target/cmop
export CLANG_RV_RV_MONITOR=/path/to/rv-monitor/target/rv-monitor

# Or add to PATH
export PATH="/path/to/cmop/target:/path/to/rv-monitor/target:$PATH"
```

### Link Errors (undefined symbols)

**Cause:** Runtime libraries not installed to resource directory.

**Solution:**
```bash
# Rebuild and install runtime
cd /path/to/llvm/build
cmake --build . --target concurrent-rv-install
# Verify: lib/clang/<version>/libConcurrentRV.so exists
#         lib/clang/<version>/librv_monitor.a exists
```

### Monitoring Not Triggering

**Cause:** Pointcut doesn't match actual code patterns.

**Solution:**
1. Check `./<prefix>aspect/__RVC_<prefix>_Monitor.h` for generated event signatures (`<prefix>` = `.mop` stem, or `crv_default` for the built-in detectors)
2. Verify `call(...)` pattern matches function name exactly
3. For `assign(...)`, ensure variable name matches declaration
4. `-frv-deadlock`/`-frv-datarace` are predictive and need the relevant runtime behavior to occur: data-race detection flags unsynchronized conflicting accesses; deadlock prediction (SPD-Online) needs the two threads' lock-orderings observed concurrently.

## How It Works

The concurrent RV integration follows this pipeline:

1. **Driver Phase** (`clang -frv*`):
   - Locate `cmop` and `rv-monitor` (PATH or env vars)
   - Pick the `.mop`: the user's `-frv=<prop.mop>`, or the built-in `crv_default.mop` when only `-frv-deadlock`/`-frv-datarace` are given
   - Create `./<prefix>aspect/` in the cwd (named after the `.mop` stem)
   - Run `cmop -v -d ./<prefix>aspect <mop>` → `<prefix>.rvm`
   - Run `rv-monitor <prefix>.rvm` → aspect, monitor .h/.cc
   - Compile monitor: `clang++ -fPIC -c *.cc && ar rcs libaspect.a *.o`
   - With `-frv-ikos`: run `ikos -a=boa` on the main input, JSON report to `./<prefix>aspect/ikos_result.json`
   - In concurrent mode (`-frv-concurrent`/`-frv-deadlock`/`-frv-datarace`): patch signatures to add `pthread_t tid`

2. **Compilation Phase**:
   - Load `libConcurrentRV.so` plugin
   - Plugin parses aspect file, inserts instrumentation calls at event points; for the detectors it also inserts the `__RVC_set_deadlock()` / `__RVC_set_datarace()` enable calls into `main`
   - With `-frv-ikos`: plugin skips array-access instrumentation on lines IKOS proved safe
   - Compile instrumented source to object file

3. **Link Phase**:
   - Link object file with `librv_monitor.a` and `libaspect.a`
   - Final executable contains monitoring code

**Project mode** (`-frv-aspect-dir=<dir>`, used by `ConcurrentRV.cmake` and `crv-cc`): the Driver Phase (cmop → rv-monitor → libaspect) runs **once** up front during pre-generation, then each source file skips it and reuses `<dir>`'s aspect — so cmop/rv-monitor run a single time regardless of project size. The Link Phase is handled by the wrapper (`CMAKE_EXE_LINKER_FLAGS` for cmake, `LDFLAGS` for make), not the driver.

4. **Runtime**:
   - Custom property (non-concurrent): monitor events execute, check property, call handlers
   - Detectors / predictive: vector-clock synchronization; SPD-Online predicts deadlocks, RaceHB reports data races — each gated on unless its flag (`-frv-deadlock`/`-frv-datarace`) is given

## More Examples

See the concurrent-runtime-verification repository for additional .mop patterns:

- **Concurrent**: `examples/Concurrent/race_simple.mop`, `double_access.mop`, `race_condition.mop`
- **Assert**: `examples/assert/assert_demo/NullCheck.mop`
- **General**: `examples/C/`, `examples/CXX/` for memory-safety patterns

Each `.mop` demonstrates different event types, pointcuts, and property specifications.

## License

This integration follows the LLVM project license. The underlying cmop/rv-monitor tools are from the JavaMOP project (Runtime Verification).
