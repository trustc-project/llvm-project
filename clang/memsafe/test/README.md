# TrustC memsafe 测试集

用 `clang -fmemsafe` 编译并运行每个 `.c` / `.tc` 用例，验证 memsafe 对各类内存违规的检出能力。
**所有"应检出"用例均经实测确认被检出**（见下方结果表）。

## 运行

```bash
# 默认用 /home/yjq/LLVM/TrustC/llvm-project/build/bin/clang
./run_tests.sh
# 或指定 clang
./run_tests.sh /path/to/clang
# 或用环境变量
CLANG=/path/to/clang ./run_tests.sh
```

输出每条用例的期望（detected/clean）与实际结果，结尾汇总 `通过 / 失败 / 已确认盲区`。
运行器对每个用例用 `MSAFE_NO_ABORT=1` 运行（报告全部违规而不在首个 abort），便于完整捕获。

## 目录结构

| 目录 | 期望 | 说明 |
|---|---|---|
| `oob/` | 检出 `out-of-bounds` | 堆/栈数组越界、内部指针越界、负下标、分配过小 |
| `uaf/` | 检出 `use-after-free` | 释放后写、成员访问、下标、别名写 |
| `double_free/` | 检出 `double-free` | 直接、经别名 |
| `invalid_free/` | 检出 `invalid-free` | 释放栈地址/非基址指针/字面量地址 |
| `null_deref/` | 检出 `null-pointer-deref` | 空指针写/读/成员 |
| `uninit_ptr/` | 检出 | 未初始化指针解引用（见下方说明） |
| `leak/` | 检出 `memory-leak` | 忘记释放、指针覆盖丢失 |
| `safe/` | 不检出 | 正常用法，验证**无误报** |
| `known_gaps/` | 不检出 | 已知盲区，如实记录 |

## 实测结果（全部通过，0 失败）

| 用例 | 检出类别 |
|---|---|
| `oob/01_heap_write_past_end` | out-of-bounds |
| `oob/03_heap_far_overrun` | out-of-bounds |
| `oob/04_internal_ptr_overrun` | out-of-bounds |
| `oob/05_stack_array_overrun` | out-of-bounds |
| `oob/07_undersized_alloc` | out-of-bounds |
| `oob/08_negative_index` | out-of-bounds |
| `uaf/01_basic_write` | use-after-free |
| `uaf/03_member_access` | use-after-free |
| `uaf/04_subscript_after_free` | use-after-free |
| `uaf/05_alias_write` | use-after-free |
| `double_free/01_simple` | double-free |
| `double_free/02_via_alias` | double-free |
| `invalid_free/01_free_stack_addr` | invalid-free |
| `invalid_free/02_free_midptr` | invalid-free |
| `invalid_free/03_free_literal` | invalid-free |
| `null_deref/01_write` | null-pointer-deref |
| `null_deref/02_read` | null-pointer-deref |
| `null_deref/03_member_arrow` | null-pointer-deref |
| `uninit_ptr/01_deref` | null-pointer-deref ⚠ |
| `uninit_ptr/02_read` | null-pointer-deref ⚠ |
| `leak/01_simple` | memory-leak |
| `leak/02_overwrite` | memory-leak |
| `safe/01_in_bounds` | （无，正确） |
| `safe/02_proper_lifecycle` | （无，正确） |

**统计：22 个 bug 用例全部检出 + 2 个安全用例无误报。**

## 说明与已知盲区

- **读操作覆盖**：堆越界读（`oob/09_heap_read_overrun.c`、`oob/10_oob_read.c`）
  与释放后读（`uaf/07_uaf_read.c`）均纳入检测用例；声明初始化器中的
  解引用、下标和成员访问保留相应插桩。
- **变量下标盲区**：`p[i]`（`i` 为变量）当前**不做**越界检查
  （`known_gaps/kg_oob_variable_index.c`）；常量下标如 `p[4]`、`p[-1]` 能检出。
- **trustc_safety.th 支持**（全部成员）：
  - `safe_malloc`/`safe_free`：**调用点**注册/注销块元数据（大小 = `sizeof(实参类型)`）；
    包装函数体内的 malloc/free 不再重复插桩（防 double-free/UAF 误报）。
  - `forget<T>()`：调用点注入 `ms_forget` —— 指针实参标记整块、聚合实参自动
    展开 _Owned 指针字段；退出泄漏扫描跳过（与 TC 静态层接受 forget 一致）。
  - `safe_printf(fmt,...)`：调用点对 fmt 注入 `ms_load(fmt,0,1)`（空指针/UAF/越界）
    与 `ms_check_uninit`——包装体内的 vprintf 解引用在头文件中不可插桩。
  - `safe_swap(l,r)`：调用点对两参注入 `ms_load(arg,0,sizeof(T))`——包装体
    内的交换解引用同理。
  - `tc_*_handler`/`set_tc_*`/`tc_*_failed`：纯回调/终止路径，无内存语义。
  - 检查注入要求实参无副作用（跳过 CallExpr 实参，防重复求值）。
  - init-list 接收者（`{.a=safe_malloc(3)}`）注册到成员路径 `s.a`（深度 1；
    语法/语义两棵 InitListExpr 共享调用节点会使 `ms_alloc` 注入两次，无害）。
  - `.tc` 用例由运行器自动附加头文件搜索路径并编入
    `libtc/src/trustc_safety/trustc_safety.tc`。
- 命中违规默认 `abort`（退出码 134）；运行器用 `MSAFE_NO_ABORT=1` 以收集全部报告。

## 新增用例

每个 `.c` 是独立、自包含的程序（带 `main`，内联注释标明违规类型）。新增时：
- 放进对应类别目录，文件名 `序号_简述.c`。
- 先 `clang -fmemsafe <case>.c -o /tmp/x && MSAFE_NO_ABORT=1 /tmp/x` 实测确认被检出，再纳入。
- 若新用例不被检出，放进 `known_gaps/`（前缀 `kg_`）并在此说明。
