# IKOStest —— 项目级（整程序）IKOS 剪桩：这批项目为什么不再往下跑

本目录下两个测试集（`NewPro/`、`RealwordPro/`）原本是逐翻译单元（逐 TU）的
IKOS 剪桩实验。RealCode 那条线做完之后，用**同一套办法**（`crv-scan` 三模式、
分析链接后的**整程序** bitcode 而不是单个 TU）把这两批项目又过了一遍，结论是
**不值得继续投入**。本文记录口径、实测数据和不继续的理由，供以后不再重复踩。

## 工具与口径

- **构建**：`crv-scan`（`make` / `--ikos make` / `--no-instrument make`）。`ikos` 模式先 `ikos-scan` 构建
  一遍拿到每个可执行文件的**链接后整程序 bitcode**，对每个可执行文件跑一次
  `ikos -a=boa`（越界分析），合并成一份项目级报告，再带报告插桩重建。
- **跑批**：`crv3.sh <项目表> [项目名...]`；项目表在各自目录的 `crv_projects.txt`，
  字段用 **Tab** 分隔：`目录 <TAB> 准备命令 <TAB> make目标 <TAB> EXTRA_CFLAGS(已弃用) <TAB> 备注`。
- **计数口径**：项目 `.o`/`.a` 里 `__RVC_Array_array` 的重定位数（**只数越界检查本体**，
  不含 `darray`/`newarray` 等注册调用；`crv-aspect/` 下监控器自身对象不计）。
  用**对象**而不是可执行文件计数，是为了同时覆盖只产出库的项目。
- **时间口径**：各模式都从 `make clean` 起冷构建，`-j16`；`ikos` 模式的时间 =
  **两遍构建 + 分析**。
- **分析上限**：单个可执行文件 300s（`RV_IKOS_SCAN_TIMEOUT`），单个项目 ikos 模式
  420s（`IKOS_CAP`）。超过就判为超时，不继续。

## 一、NewPro —— 有可执行文件，能跑

整程序口径（本次，`crv3.sh`）：

| 项目 | 基线(s) | 全插桩(s) | 剪桩(s) | 全插桩 | 剪后 | 消除率 | 状态 |
|---|---|---|---|---|---|---|---|
| byacc-20240109 | 0.93 | 1.13 | 131.35 | 634 | 143 | **77.4%** | ok |
| tree-2.1.3 | 0.30 | 1.12 | 8.62 | 263 | 130 | **50.6%** | ok |
| nasm-2.16.03 | 1.65 | 2.84 | 97.33 | 2435 | 2192 | 10.0% | 分析超时，只剪到一部分 |
| grep-3.11 | 2.82 | 3.05 | 8.23 | 2018 | 2018 | 0% | ikos-analyzer 崩溃 |
| jq-1.7.1 | 2.98 | 2.27 | 229.95 | 2962 | 2962 | 0% | ikos-analyzer 崩溃 |

旧口径（逐 TU，`NewPro/README.md`）：byacc -74.3%、tree -62.0%、nasm -20.3%、
awk -13.7%、chibicc -11.6%、dash -10.5%、jq -7.7%、grep -0.9%。

## 二、RealwordPro —— 大多跑不动

**整程序口径**（本次实际跑到的部分）：

| 项目 | 基线(s) | 全插桩(s) | 剪桩(s) | 全插桩 | 剪后 | 状态 |
|---|---|---|---|---|---|---|
| cJSON-1.7.16 | 0.14 | 1.25 | 1.54 | 196 | 196 | 纯库，无可执行文件，未分析 |
| zlib-1.3.1 | 0.35 | 1.27 | 1.51 | 1102 | 1102 | 纯库，无可执行文件，未分析 |
| jansson / lzo / yaml / expat | — | — | — | — | — | 基线构建失败（缺 `config.status`） |

其余 7 个未跑完即停（原因见下）。

**旧口径**（逐 TU，`RealwordPro/RESULTS_TABLE.tsv`，计数含**全部** `__RVC_Array_*`，
比上面宽，故绝对数大得多）：

| 项目 | 全插桩 | 剪后 | 消除率 |
|---|---|---|---|
| cJSON-1.7.16 | 1682 | 1096 | 34.8% |
| pigz-2.8 | 2102 | 1714 | 18.5% |
| lzo-2.10 | 3967 | 3667 | 7.6% |
| libpng-1.6.40 | 19559 | 18376 | 6.0% |
| gzip-1.13 | 3131 | 2946 | 5.9% |
| zlib-1.3.1 | 8672 | 8192 | 5.5% |
| expat-2.5.0 | 13971 | 13311 | 4.7% |
| bzip2-1.0.8 | 10660 | 10183 | 4.5% |
| yaml-0.2.5 / jansson-2.14 / lua-5.4.6 | — | — | 2~3% |
| redis | 78210 | 77545 | 0.9% |
| sqlite-autoconf-3430100 | 196066 | 196066 | **0.0%** |
| 合计 | 368801 | 362761 | 1.6% |

## 三、为什么不继续

按"卡在哪一步"分类。**前五类是方法/环境的硬限制，不是没调好**；第六类是结论本身。

### 1. 目录是空的（4 个）

`NewPro/awk`、`NewPro/chibicc`、`NewPro/dash`、`NewPro/tinycc` —— **没有源码**，
这个副本里只剩空目录名。它们的旧数据来自另外的机器，无法在这里复现。

### 2. 已知构建就不支持（1 个）

`NewPro/gawk-5.3.0` —— `regex.o` 织入时触发插件断言
`Decl already exists in LocalDeclMap`（见 `NewPro/README.md`）。

### 3. 基线构建就失败（NewPro/mbedtls）

`mbedtls-3.5.2` 连**不插桩**的基线都编不过（默认目标与 `make lib` 都不通），
后面两列无从谈起，直接放弃。

### 4. 纯库：没有可执行文件，整程序分析无从下手（7 个）

`cJSON`、`zlib`、`jansson`、`lzo`、`yaml`、`expat`、`libpng` 只产出 `.a`/`.so`，
**没有可执行文件**。整程序 IKOS 的前提是"链接后的程序 + 一个真实的 `main`"，
纯库既没有 `main` 也没有链接产物，`crv-scan --ikos` 的 Pass A 拿不到
`.ikosbin`，于是分析阶段什么都没发生、剪桩数为 0。

> 这是**方法本身的边界**：`RealCode/` 那批之所以有效，是因为它们都有可执行文件。
> 要让纯库也能剪，得另外造一个代表性 driver（用它的测试/示例程序）当分析入口，
> 成本高、且造得不好会得出偏乐观的结论——不做。
>
> （上面 cJSON 34.8% / zlib 5.5% 是旧的**逐 TU** 口径，逐 TU 不需要可执行文件，
> 所以它覆盖得了库；整程序口径覆盖不了。两套口径别混着看。）

### 5. 分析自己崩 / 超时（3 个）

- `jq-1.7.1`：`ikos-analyzer` 在**收尾释放 IR** 时踩 LLVM 断言
  `Value::~Value(): Assertion 'materialized_use_empty()' failed`，跑满 225s 才挂。
- `grep-3.11`：`ikos-analyzer` 在处理 `memset` 时踩 ikos core 断言
  `ValueDomain::mem_set: unexpected literal for value`。（它自己的 autotools
  生成物也全是坑：缺 `config.status`、缺 `.deps/*.Po`、容器没有 `texinfo`/`autoconf`，
  逐个 touch/`./config.status`/`MAKEINFO=true` 才勉强编过。）
- `nasm-2.16.03`：整程序 bitcode 的区间分析是**单线程**（`-proc=inter -j=1`），
  RSS 一度到 **15GB**（机器 20GB），10 分钟跑不完，按 5 分钟上限掐掉；
  只靠另一个小可执行文件（ndisasm）的报告剪到 10%。

这三类都是**工具侧 bug / 资源限制**，不是配置问题。要真正解决得改 IKOS 本身
（`mem_set` 的 literal 处理、IR 释放的 use-list 维护、分析的内存与并行），
超出"剪枝工具"的范围。

### 6. 能跑，也剪不动（RealwordPro 的绝大部分）

上表里 RealwordPro 的消除率**普遍 2~8%**，redis 0.9%，sqlite **0.0%**，
合计只有 1.6%。这不是没调好，是这批项目的代码形态决定的：

- **剪得动的类型 = 常量下标查表**。`byacc` 的 LALR 表、`tree` 的 pattern 表，
  下标是编译期常量或很短的表索引，IKOS 的区间分析能直接证出"恒在界内"，
  于是 50~77% 的检查被剪掉。NewPro 里恰好各有一个这样的样本。
- **剪不动的类型 = 指针漫游**。RealwordPro 整批都是这种：
  解析器（expat / yaml / jansson / cJSON）、压缩器（zlib / lzo / bzip2 / pigz）、
  解释器（lua / redis / sqlite）。下标是 `p++` 沿缓冲区走出来的，
  区间分析证明不了界内，只能全留。

换句话说：**不是"项目级分析没用"，而是"这套区间分析只对特定代码形态有效"**。
再往下跑 RealwordPro，产出的是同一个结论的更多行数，边际收益为零。

## 四、结论

1. **正面样本已经有了**：`byacc`（-77%）和 `tree`（-51%）证明项目级 IKOS 剪桩
   在"常量下标查表"型程序上确实有效，值得写进结论。
2. **反面样本也齐了**：`jq`/`grep`/`nasm` 说明工具在指针密集程序上会崩或超时，
   RealwordPro 那批说明即便跑通也剪不动。
3. **纯库是方法的边界**，需要额外造 driver，不划算。
4. 因此 `NewPro/`、`RealwordPro/` 两个目录**就此收尾**，保留本文与各自的
   `RESULTS_TABLE.tsv` / `README.md` 作为证据，不再重跑。

## 复现

```sh
# 单个项目（NewPro 为例）
cd clang/concurrent-rv/test/IKOStest
JOBS=16 ./crv3.sh NewPro/crv_projects.txt tree-2.1.3

# 按表里列出的几个一起跑
JOBS=16 ./crv3.sh NewPro/crv_projects.txt byacc-20240109 tree-2.1.3

# 分析上限：单可执行文件 300s / 单项目 420s（默认）
ANALYZE_CAP=300 IKOS_CAP=420 JOBS=16 ./crv3.sh NewPro/crv_projects.txt nasm-2.16.03
```

结果写入各自目录的 `results_crv3.tsv`（每次运行覆盖，只含本次跑的项目）；
每个项目的完整构建日志是 `crv3_none.log` / `crv3_rv.log` / `crv3_ikos.log`。

## 附：跑批时踩到的环境坑（下次直接绕）

- **表字段别用 `|` 分隔**：准备命令里常有 `||`，会被拆错；`crv3.sh` 用 **Tab**。
- 这批 autotools 树**复制时丢了 `config.status`**，直接 `make` 会去重跑
  `autoreconf`/`configure` 而容器里没有 autoconf/automake/texinfo。用表里的
  「准备命令」列先补 `./configure`（幂等写法 `[ -f config.status ] || ./configure ...`），
  或 `touch` 掉过期生成物 + `MAKEINFO=true`。
- 有些 Makefile 里记着**原机器的绝对路径**（`/home/yjq/LLVM/...`），
  表现为 `.../missing: No such file or directory`；重跑一次 `./configure` 即可修正。
