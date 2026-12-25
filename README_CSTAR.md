# C* 验证：`clang -cstar-verify`

TrustC 集成了 C* 验证工具链：`clang -cstar-verify` 先把 `.tc` 源码改写为 C，再对改写结果
运行 `cstarc tc` 完成验证。

## 运行环境要求

C* 工具链为预编译的 x86-64 Linux 二进制，**最低支持 Ubuntu 22.04**（或等价的发行版）。这些
二进制对系统运行库的最低版本要求为：

- glibc ≥ 2.35（`hol_light_server` 需要 `GLIBC_2.35`）；
- libstdc++ 提供 `GLIBCXX_3.4.30` 与 `CXXABI_1.3.13`（`cst_clang` / `cst_clangd` 需要，对应
  GCC 12 运行库，即 Ubuntu 22.04 的 `libstdc++6`）。

Ubuntu 22.04 自带 glibc 2.35 与满足上述要求的 `libstdc++6`，无需额外安装。更低版本的发行版会因
`version 'GLIBC_2.35' not found` 或 `version 'GLIBCXX_3.4.30' not found` 而无法运行。

## 解压工具链

C* 工具链以 `cstar.tar.xz` 的形式随仓库分发，构建前需先解压到仓库根目录：

```bash
tar xf cstar.tar.xz
```

解压得到 `cstar/{bin,include,lib}`。该目录不纳入版本管理（见 `.gitignore`）。

## 构建与安装

按 [README.md](README.md) 正常构建安装即可，`ninja install` 会把 C* 的 `bin/`、`include/`、
`lib/` 一并合并到 `<install_dir>`，因此 **`CSTAR_HOME` 就是安装目录本身**：

```
<install_dir>/
  bin/      clang, cstarc, cst_clang, hol_light_server, ...
  include/  cstar.h, proof_*.h, ...
  lib/      libcstar.a, libsac.so,
            clang/15.0.4/   TrustC clang 的 resource dir
            clang/20/       C* 自带 cst_clang 的 resource dir
```

相关配置项：

- `ENABLE_CSTAR=ON`：安装 C* 工具链，默认开启。若 `cstar/` 不存在则自动跳过，不影响构建。
- `CSTAR_DIST_DIR=<repo>/cstar`：C* 二进制分发目录，默认为仓库根目录下的 `cstar/`。

注意：改写由 TrustC 的 clang 完成，而生成的验证程序由 C* 自带的 `cst_clang`（clang 20）编译
——C* 的头文件用到了 C23 特性，TrustC 的 clang（15.0.4）无法编译，两者不能互相替代。

## 使用

```bash
clang -cstar-verify foo.tc
```

流程为两步：

1. `clang` 以 `-rewrite-tc -std=c2x` 把 `foo.tc` 改写为 **同目录下的 `foo.c`**，其中的
   `[[tc::...]]` 标注按源码原样保留；
2. `cstarc tc foo.c` 完成验证（`CSTAR_HOME` 由 clang 自动传入）。

验证结束后流程即终止，不生成目标文件或可执行文件。改写出的 `foo.c` 会保留在磁盘上，验证失败
时可用于排查。

`-cstar-verify` 只接受 `.tc` / `.th` 输入；对其他类型的输入会告警并忽略该选项。

`CSTAR_HOME` 默认取安装目录，也可用环境变量覆盖：

```bash
CSTAR_HOME=/path/to/cstar clang -cstar-verify foo.tc
```

## 运行前提

1. **`cstar.toml`**：`cstarc` 从**源文件所在目录**逐级向上查找该文件，找不到会报
   `no cstar.toml found in ...; run 'cstarc init' first`。用 `cstarc init` 生成默认配置即可，
   通常无需改动。

2. **HOL Light 证明服务**：需事先启动，否则报 `error: cannot connect to hol light server`。
   该服务自身也要通过 `CSTAR_HOME` 定位 `hol_light_server`，默认取安装目录，也可用环境变量：

   ```bash
   export CSTAR_HOME=<install_dir>
   cstarc server        # 默认监听 127.0.0.1:7000，首次加载约需数十秒
   ```

## C* 标注语法

完整示例：

```c
[[tc::include("cstar.h")]];

[[tc::global(
  typedef struct hol_term term;
)]];

[[tc::function(
  void helper(term x) {
    // TODO
  }
)]];

[[tc::global(
  term zero = `0i`;
  term one = `1i`;
)]];

int add(int x, int y)
  [[tc::requires(`fact(0i <= x && x <= 100i && 0i <= y && y <= 100i)`)]]
  [[tc::ensures(`fact(__return == x + y)`)]]
{
  [[tc::proof(
    term st = cst_get_symbolic_state();
  )]];
  int z;
  z = x + y;
  return z;
}
```

要点：

- `[[tc::include(...)]]` 引入 C* 头文件；`cstar.h` 由它引入，不需要在 `cstar.toml` 里额外配置
  `cflags`。
- `[[tc::global(...)]]` / `[[tc::function(...)]]` 定义验证期可见的 ghost 类型、变量和函数。
- `[[tc::requires(...)]]` / `[[tc::ensures(...)]]` 写函数契约，**必须放在形参列表的右括号之后、
  函数体之前**；写在函数之前的 `[[tc::...]]` 会被改写过程丢弃。
- 契约中的性质是反引号包围的 HOL 项（如 `` `fact(__return == x + y)` ``），整数字面量带 `i`
  后缀；函数返回值用 `__return` 表示。
- `[[tc::proof(...)]]` 在函数体内书写证明步骤。

## 测试

在 `cstar-integration-tests` 下收集了若干测试程序。测试流程如下：

- 确保 `<install_dir>/bin` 已在 `PATH` 环境变量中。
- 启动 HOL Light 证明服务：`cstarc server`
- 运行测试脚本：`./verify_all.sh`

期望的输出为：
```
=== t1_contract.tc ===
PASS  t1_contract.tc (all VCs discharged)
=== t2_invariant.tc ===
PASS  t2_invariant.tc (all VCs discharged)
=== t3_pointer.tc ===
PASS  t3_pointer.tc (all VCs discharged)
=== t4_proof.tc ===
PASS  t4_proof.tc (all VCs discharged)
=== t5_reverse.tc ===
PASS  t5_reverse.tc (all VCs discharged)

========================================
Verified 5 file(s): 5 passed, 0 failed.
```
