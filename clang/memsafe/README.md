# TrustC memsafe —— 构建与使用说明

TrustC 的 C/C++ 运行时内存安全检查工具，已集成进 clang 源码树（本目录）。
开启 `-fmemsafe` 后，clang 在编译期对源码做 AST 级插桩，并在链接期自动接入运行时库，
**一条命令即可**：`clang -fmemsafe foo.c -o foo`。运行时命中违规会向 stderr 打印并 abort。

---

## 1. 这是什么

由两部分组成，都随 clang 一起编译、自动装进 clang 资源目录：

| 工件 | 作用 | 本目录来源 |
|---|---|---|
| `libKnitC.so` | clang AST 插桩插件（在每个 malloc/free/解引用/赋值等位置注入 `ms_*` 调用） | `plugin/` |
| `libmemsafe.a` | 运行时库，提供 `ms_*` 函数，维护影子元数据做时间/空间检查 | `runtime/` |
| `memsafe_api.h` | 运行时顶层 API 头 | `runtime/` |

`plugin/` 通过本地模式的 ANTLR（`antlr/`，vendored runtime + 预生成 grammar）解析 aspect 描述；


可检测的违规类别（`[memsafe]` 输出）：

| 类别 | 含义 |
|---|---|
| `out-of-bounds` | 越界读写（堆/栈数组、内部指针） |
| `use-after-free` | 释放后使用 |
| `double-free` | 双重释放 |
| `invalid-free` | 非法指针释放 |
| `null-pointer-deref` | 空指针解引用 |
| `uninit-pointer-use` | 未初始化指针使用 |
| `memory-leak` | 内存泄漏 |

---

## 2. 构建

> 路径约定：源码树 `$TREE = /home/yjq/LLVM/TrustC/llvm-project`，构建目录 `$TREE/build`。
> 开关 `CLANG_BUILD_MEMSAFE`（在 `clang/CMakeLists.txt` 中）默认 **ON**，所以默认就编 memsafe。

### 2.1 从零构建（全新环境）

```bash
cd /home/yjq/LLVM/TrustC/llvm-project
mkdir -p build && cd build
cmake -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_COMPILER=/usr/bin/cc \
  -DCMAKE_CXX_COMPILER=/usr/bin/c++ \
  -DLLVM_ENABLE_PROJECTS="clang" \
  -DLLVM_TARGETS_TO_BUILD="all" \
  -DLLVM_ENABLE_ASSERTIONS=ON \
  -DLLVM_ENABLE_RTTI=OFF \
  -DLLVM_ENABLE_EH=OFF \
  -DCLANG_BUILD_MEMSAFE=ON \
  ../llvm
make -j"$(nproc)"            # 全套；或只编 clang + memsafe 见 2.3
```

> `ENABLE_TC`（TrustC）默认 ON，无需手传。`-DCLANG_BUILD_MEMSAFE=ON` 因默认 ON 也可省略，写出来更清晰。
> 首次构建耗时较长（clang 单体 ~3.5GB，静态链接）。

### 2.2 增量重编（改了 driver / 大改之后）

```bash
cd /home/yjq/LLVM/TrustC/llvm-project/build
cmake .                      # 重新生成（CMakeLists 有改动时）
make -j"$(nproc)" clang      # 重链 clang
```

### 2.3 只重建 memsafe（改了 plugin / runtime 代码，不动 clang）

```bash
cd /home/yjq/LLVM/TrustC/llvm-project/build
make -j"$(nproc)" clang memsafe-install
```

`memsafe-install` 目标会：编译 `libKnitC.so` / `libmemsafe.a`，并把它们连同 `memsafe_api.h`
拷进 clang 资源目录 `build/lib/clang/15.0.4/`。**一次 make，工件全装好。**

### 2.4 验证工件已就位

```bash
TREE=/home/yjq/LLVM/TrustC/llvm-project
RES=$("$TREE/build/bin/clang" -print-resource-dir)
ls -la "$RES/libKnitC.so" "$RES/libmemsafe.a" "$RES/include/memsafe_api.h"
```

三个文件都在即 OK。

### 2.5 想关掉 memsafe（编纯上游 clang）

```bash
cmake -DCLANG_BUILD_MEMSAFE=OFF .
make -j"$(nproc)" clang
```

---

## 3. 使用

把 clang 放进 PATH（或用全路径）：

```bash
export PATH=/home/yjq/LLVM/TrustC/llvm-project/build/bin:$PATH
```

### 3.1 基本用法：插桩 + 链接运行时，一步到位

```bash
clang -fmemsafe foo.c -o foo
./foo
```

### 3.2 分离编译（编译期插桩、链接期接运行时）

```bash
clang -fmemsafe -c foo.c -o foo.o      # 只插桩，不链接
clang -fmemsafe foo.o -o foo           # 链接期自动追加 libmemsafe.a
```

### 3.3 关闭 / 覆盖

不带 `-fmemsafe` 时 clang 与上游完全一致（惰性，零开销）。`-fno-memsafe` 可覆盖，**后出现的 flag 生效**：

```bash
clang foo.c -o foo                              # 普通编译
clang -fmemsafe -fno-memsafe foo.c -o foo       # → 关闭
clang -fno-memsafe -fmemsafe foo.c -o foo       # → 开启
```

### 3.4 查看插桩后的源码（可选）

`-fmemsafe` 与 `-fmemsafe-print` 是两种**独立模式**，各自单独使用，不一起传：

- `clang -fmemsafe foo.c -o foo`：插桩 + 链接运行时，正常构建，**不会**在磁盘留下插桩源码。
- `clang -fmemsafe-print foo.c -o foo`：与 `-fmemsafe` 完全一致地插桩 + 链接，并**额外**在当前目录
  生成 `<源文件名>_instrumentation.i`，便于查看插件注入了哪些 `ms_*` 调用。

```bash
clang -fmemsafe        foo.c -o foo   # 正常构建，无 .i
clang -fmemsafe-print  foo.c -o foo   # 额外生成 foo_instrumentation.i
```

`-fno-memsafe-print`（默认即此）可显式关闭 `.i` 的生成，后出现的 flag 生效。该文件仅作调试查看用，
不参与编译与链接。

### 3.5 运行输出

- 命中违规：向 **stderr** 打印 `[memsafe] <类别> at <文件>:<行>:<列>` 并 `abort()`（退出码 **134**）。
- 默认命中首个即 abort；想**一次报告所有违规再退出**：
  ```bash
  MSAFE_NO_ABORT=1 ./foo
  ```

### 3.6 示例

```bash
cat > /tmp/oob.c <<'EOF'
#include <stdlib.h>
int main(void) {
    int *p = (int*)malloc(2 * sizeof(int));
    p[5] = 1;            /* 越界 */
    free(p);
    return 0;
}
EOF
clang -fmemsafe /tmp/oob.c -o /tmp/oob
/tmp/oob
# [memsafe] out-of-bounds at /tmp/oob.c:4:9
# 已中止 (核心已转储), 退出码 134
```

---

## 4. 工作原理

`-fmemsafe` 在 clang driver 里挂了两处（仅当 flag 出现时生效，不带则**完全惰性**）：

1. **编译期**（`clang/lib/Driver/ToolChains/Clang.cpp`，搜 `OPT_fmemsafe`）：
   `-load <资源目录>/libKnitC.so`、`-add-plugin KnitC`、`-plugin-arg-KnitC -aspectpath=memsafe`、
   `-include <资源目录>/include/memsafe_api.h`。
2. **链接期**（`clang/lib/Driver/ToolChains/Gnu.cpp`，搜 `OPT_fmemsafe`）：
   在用户对象之后追加 `<资源目录>/libmemsafe.a`。

三个工件由本目录构建并装进资源目录 `build/lib/clang/15.0.4/`，driver 用 `ResourceDir` 自动定位，
**不依赖** `KNIT_LIB` 等环境变量。

> ⚠️ 链接钩子当前仅在 **GNU/Linux**（`Gnu.cpp`）生效。其它平台需在对应 link tool（`Darwin.cpp`/`MSVC.cpp` 等）加同样分支。

---

## 5. 维护指引（改了东西去哪改）

| 想改 | 文件 |
|---|---|
| `-fmemsafe` driver 行为 / 新增 flag | `clang/include/clang/Driver/Options.td`、`clang/lib/Driver/ToolChains/Clang.cpp`、`.../Gnu.cpp` |
| 插桩逻辑（哪些位置注入 `ms_*`） | `plugin/src/cxx/CXXAstTransForm.cpp`（`memsafeMalloc`/`memsafeFree`/`memsafeDeref` 等） |
| 插桩 matcher | `plugin/src/cxx/CXXCodeRefactorASTConsumer.cpp`（`memsafe-*` bind） |
| 运行时检查逻辑（影子表/越界/UAF） | `runtime/memsafe_common/ms_shadow.{c,h}`、`runtime/memsafe_spatial/spatial.c`、`runtime/memsafe_temporal/temporal.c` |
| 顶层 API / 报告格式 / abort | `runtime/memsafe.c`、`runtime/memsafe_common/ms_report.c`、`runtime/memsafe_api.h` |
| ANTLR aspect 解析（本地模式） | `antlr/`（改 `.g4` 后用 `ANTLR_REGENERATE=ON` 重生成，需 Java） |

> 所有源文件（含 `.c`）都走 CXX 路径；`plugin/src/c/` 实际未使用，保留以免动构建 glob。
> 改完运行时/插件后，回 `build/` 跑 `make clang memsafe-install` 同步进资源目录即可。



cmake -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_C_COMPILER=/usr/bin/cc \
    -DCMAKE_CXX_COMPILER=/usr/bin/c++ \
    -DLLVM_ENABLE_PROJECTS="clang" \
    -DLLVM_TARGETS_TO_BUILD="X86" \
    -DLLVM_ENABLE_ASSERTIONS=ON \
    -DLLVM_ENABLE_RTTI=OFF \
    -DLLVM_ENABLE_EH=OFF \
    -DCLANG_BUILD_MEMSAFE=ON \
    ../llvm


