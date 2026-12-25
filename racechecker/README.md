# RaceChecker

RaceChecker 是 TrustC 的数据竞争检测后端。Clang 使用
`-fverify=datarace` 时，先将 `.tc` 文件重写为临时 C 文件，再调用
`dranalysis` 完成分析。

## 构建顺序

RaceChecker 与 LLVM/Clang 没有编译依赖，可以在 TrustC 构建完成后单独
构建。所需系统依赖统一维护在仓库根目录的 `requirements_apt.txt` 中。

先按照根目录 `README.md` 构建并安装 TrustC，然后回到仓库根目录执行：

```bash
make -C racechecker/src cbmc.dir
test -x racechecker/src/cbmc/dranalysis
cmake --build build --target install-trustc-datarace
```

TrustC 配置阶段会始终生成 `install-trustc-datarace` 目标。即使当时
`dranalysis` 尚未构建，也不需要重新配置或重新编译 LLVM；在 RaceChecker
构建完成后执行该安装目标即可。

默认情况下，CMake 从
`racechecker/src/cbmc/dranalysis` 安装分析器，并将其复制到：

```text
<install_dir>/libexec/trustc/dranalysis
```

如果 RaceChecker 位于其他目录，可重新配置现有 TrustC 构建目录：

```bash
cmake -S llvm -B build \
  -DDATARACE_ANALYZER_PATH=/absolute/path/to/dranalysis
cmake --build build --target install-trustc-datarace
```

## 独立验证

仓库包含已经适配的 `minisat-2.2.0`，不需要执行
`make minisat2-download`。可使用 pthread 测试检查分析器：

```bash
racechecker/src/cbmc/dranalysis \
  --unwind 2 racechecker/src/cbmc/pthread-tests/racy.c
```

输出中应包含 `Potential Races` 和 `Potential Race Count`。如需排除已有
对象文件的影响，可清理后重新构建：

```bash
make -C racechecker/src clean
make -C racechecker/src cbmc.dir
```

## 在 TrustC 中使用

将 TrustC 安装目录加入 `PATH` 后执行：

```bash
clang -fverify=datarace examples/race.tc -pthread -o build/race-demo
```

Clang 会按以下顺序查找 `dranalysis`：

1. `<install_dir>/libexec/trustc/dranalysis`
2. 当前源码树中的 `racechecker/src/cbmc/dranalysis`
3. `PATH` 中的 `dranalysis`

RaceChecker 的循环展开次数和其他分析参数由 Clang 驱动提供默认值，不需要
用户显式指定。检测报告输出到终端，不自动创建 `result.txt`；发现数据竞争
后，正常的编译和链接流程仍会继续执行。

如果 Clang 报告找不到 `dranalysis`，请检查安装目录中的文件是否存在且具有
执行权限，然后重新执行：

```bash
cmake --build build --target install-trustc-datarace
```
