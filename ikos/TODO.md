# TrustC ACSL/IKOS 后续待办

> 已完成架构、行为约定与测试入口见仓库根目录 `CLAUDE.md`。本文件只记录
> **未完成**事项。

## 1. 调用点能力缺口

以下场景在调用点不检查或只给 warning，不能当作“该调用点已验证”。

| 场景 | 当前行为 | 计划 |
| --- | --- | --- |
| 结构体/聚合类型形参 | 调用点发 `warn_acsl_contract_not_checked` 并跳过；函数体入口/返回处仍检查 | 把实参拷贝到临时对象，按位置绑定形参（约 100~150 行） |
| 变参函数 | 调用点发 warning 并跳过 | 只绑定前 N 个命名形参，`...` 实参正常求值 |
| 函数指针/间接调用 | 静默跳过，不检查目标函数的契约 | 在“有契约的函数被取地址”处诊断，或做简单局部指针解析；按类型匹配契约（EVA 支持）在 IKOS 侧暂无对应机制 |
| 聚合返回值上的 `\result.field` | Sema 报 `err_acsl_result_not_scalar` | 让 `__builtin_acsl_result` 返回聚合左值 |
| `\old(聚合对象)` | Sema 报 `err_acsl_old_not_scalar` | 结构/数组快照 |
| 契约只写在定义上、调用点在定义之前 | 单遍 codegen 看不到；定义处发 `warn_acsl_contract_on_definition` | 两遍编译（先 `-emit-pch`，再 `-x ast`），见 §2 |

## 2. 语义与工具

- 两遍编译（先 `-emit-pch` 解析整个 TU，再 `-x ast` 生成 IR），让契约只写在
  定义上时也能覆盖定义之前的调用点（同时解决 §1 最后一行）。
- 与 Frama-C 对齐的数学整数语义。调研结论：IKOS 导入 `__int128` 乘法会误报
  溢出（64 位值相乘即报 signed overflow），`long long` 可用；实现前先确认
  不带 `nsw/nuw` 的 `i64` 算术不会触发溢出检查。
- `ikos-pp` 对 `!tc.acsl` / `!tc.acsl.origins` 的一致性校验：检查调用被删除、
  调试位置被删除、行号被篡改时应报错；并补 IR 变异测试。
- `-ast-dump` 显示契约：`AcslContractAttr` 目前没有拼写形式（spelling）。
- `.th` 头文件与多翻译单元场景的验证 IR。
- IKOS 参数目前只暴露固定组合，后续按需增加（`--entry-points`、`--proc`、
  `--display-inv`、`--status-filter`、`--format`）。
- 允许用户指定 IKOS 头文件目录（目前固定为驱动目录的 `../include`）。
- `TY_AcslParsed` 标记类型改名为 `TCVerify`，让 `-ccc-print-phases` 更易读。

## 3. 测试与仓库维护

- `clang/concurrent-rv/test/cmake_proj` 在 lit 中显示 UNRESOLVED：其
  `CMakeLists.txt` 被 lit 当成没有 `RUN:` 的测试。需要改名或加目录级
  `lit.local.cfg` 排除；既有问题，与探测器功能无关。
