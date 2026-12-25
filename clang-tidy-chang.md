# clang-tidy 改动记录

记录 `clang-tools-extra/clang-tidy/`（含 `test/clang-tidy`、`docs/clang-tidy`）的功能性改动。
只写“改了什么、为什么、影响面”，不记录代码细节；构建与验证状态单列。

---

## 2026-11-02

### 1. 移除两个脚手架检查器（21 → 19 条）

- 移除 `trustc-hello-world` 与 `trustc-genericunusedparam`。
- 原因：二者是 `add_new_check.py` 生成的占位实现，从未落地为真实规则——逻辑是对每个函数报“不够 awesome”，在默认规则集下会给每个函数各加一条假警告（22 行样例实测 17 条警告中 12 条来自它们）。
- 影响面：默认 `trustc-*` 规则集不再产生假警告。连带删除源文件、构建入口、测试用例、文档页，以及检查器总表与 Release Notes 中的对应条目。

### 2. 移除 `trustc-operatorattr`（19 → 18 条）

- 原因：该规则不可达。语言前端已经拒绝“属性标在非全局函数上”的写法，clang-tidy 只在代码本来就编译失败的场景里重复一条警告；而“属性用在全局函数上”是合法用法。
- 依据：`clang/lib/Sema/SemaDecl.cpp` 对带该属性的方法/`_Trait` 函数直接报 `err_unsupport_overload_fun`；`SemaTCOverload.cpp` 已完整校验运算符重载的参数个数、返回类型与支持集合。
- 过程：先把判定从“已在用属性”改为“属性用错位置”，实测合法代码不再误报，但违规写法在语法或语义阶段即被拒绝，测试无法通过 `check_clang_tidy`，因此删除整条规则。

### 3. 修正文档中的“Offers fixes”标记

- 7 条 `trustc-*` 规则在检查器总表里被标为“提供自动修复”，实际只有被移除的两个脚手架检查器产生 fix-it。

### 4. `tc-access-specific-type`：去掉进程级全局状态与隐藏命令行开关

- 文件级静态收集表改为检查实例成员（clang-tidy 每个翻译单元新建实例），避免跨文件污染与悬空 AST 节点。
- 隐藏的全局命令行开关 `-check-load-only` 改为配置项 `CheckLoadOnly`（默认 `false`）。

### 5. `tc-add-new-field` 与 `tc-explicit-cast` 小修

- `tc-add-new-field`：补匹配结果空指针保护；移除一条孤立的 note 诊断。
- `tc-explicit-cast`：同一表达式同时命中“转出/转入”时只报一次。

### 6. 新增 `tc` 模块测试

- 新增 3 个 lit 用例：`checkers/tc/access-specific-type.tc`、`add-new-field.tc`、`explicit-cast.tc`。

### 7. 补充 `trustc-traitmethodcount` 测试

- 新增 `checkers/trustc/trait-method-count.tc`：6 个方法告警、5 个不告警。

### 8. `async-no-await` 测试去掉硬编码路径

- 删除 `-assume-filename=test.tc` 与写死 `15.0.4` 版本目录的 `-I`。

### 9. 补齐检查器文档

- 检查器文档页由 `FIXME` 占位改写为正式说明（检测什么、为什么、示例、配置项、边界）；检查器头文件的 `/// FIXME: Write a short description.` 换成一句简介；Release Notes 中每条规则的 `FIXME: add release notes.` 补成一句话。

### 10. 新增规则 `trustc-genericunusedparam`（泛型参数未使用，18 → 19 条）

- 对应官方规则清单的 `GL-02`（`clang/docs/TC/tc_style_check_rules.md` 未收录，但设计文档与被移除的脚手架注释都提到过）。
- 检测：泛型函数的类型参数没有出现在参数/返回类型中，或泛型记录的参数没有出现在字段中。
- 依据：编译器对这类写法完全静默（实测 `T take<T>(int)`、`struct Box<T> { int v; }` 均无诊断），现有规则也不覆盖。
- 影响面：新增一条 warning，只报“完全没用到”的参数，不猜测意图。

### 11. 新增规则 `trustc-nonnullcompare`（`_Nonnull` 与 null 比较，19 → 20 条）

- 检测：`_Nonnull` 指针与空指针常量做 `==` / `!=`，比较结果恒定。
- 依据：默认编译和 `-nullability-check=all` 下都不报（实测），而该 flag 只覆盖赋值与传参；这类比较是死逻辑或误解。
- 影响面：新增一条 warning；可空指针与 null 比较不报，`if (p)` 这类布尔用法暂不覆盖。

### 12. 增强 `trustc-safeunsafetype`（SZ-01 递归安全类型）

- 原来只看签名里的直接类型：裸指针、union。
- 现在会展开 struct 字段递归判断（深度上限 4，带环检测），所以“含裸指针字段的 struct”作为 `_Safe` 参数也会报。
- 依据：规则清单明确要求“安全类型递归定义，包含不安全成员的 struct 也为不安全”，原实现只做了浅层。

### 13. 增强 `trustc-basictypeextmethod`（MF-03 阈值化）

- 原来对每个基础类型成员函数都报；现在按翻译单元统计，同一基础类型的方法数达到 3 个才报，并一次性报出该类型的各个方法。
- 依据：规则清单写的是“统计方法数量，超过阈值再提醒”，原实现与清单不符，且对单个 helper 产生噪声。

### 14. 测试运行方式（排障记录）

- 现象：直接对源码目录跑 `llvm-lit` 时 20 个用例全失败，报 `FileNotFoundError: 'FileCheck'`。
- 原因：`check_clang_tidy.py` 直接调用裸 `FileCheck`，依赖 `PATH`；从源码目录启动 lit 不会把构建产物目录加入 `PATH`，而当时也只构建了 `clang-tidy`/`clang`。
- 处理：补建 `FileCheck`、`count`；改用构建树里的测试目录作为 lit 入口（自带正确环境），或对源码目录入口显式加 `PATH`。

### 验证状态

- 构建：Release、仅 X86、`LLVM_ENABLE_PROJECTS="clang;clang-tools-extra"`、`LLVM_PARALLEL_LINK_JOBS=1`，产物在 `build-verify/`。注意本仓库根目录没有 `CMakeLists.txt`，必须 `cmake -S llvm -B build-verify`。
- 测试：`checkers/trustc` + `checkers/tc` 共 **21 passed / 2 expectedly failed / 0 failed**。
- 规则注册：`clang-tidy --list-checks --checks='-*,trustc-*,tc-*'` 共 **23 条**（20 trustc + 3 tc）。
- 文档：只做结构自查（标题下划线、指令缩进），未跑 Sphinx。

### 已知缺陷（未修）

- `tc-access-specific-type` 采用“两阶段收集”：匹配回调按 AST“内层先、外层后”触发，目标成员表达式总在所属赋值/调用之前入表，导致规避判定在多数场景失效（可能多报）。正确做法是在目标回调里回溯父节点判断。
- `trustc-nocvmethod`、`trustc-destructorextraparams` 的样例仍未触发诊断（XFAIL 保留），需要能触发各自分支的语法样例。
- `trustc-nonnullcompare` 只覆盖 `==`/`!=`，`if (p)` 这类布尔用法未覆盖。

---

## 外部联动（不在本仓库）

- `tcsa`：默认规则集收敛为单一定义来源，并去掉对已实现规则的旧排除项；`trustc-hello-world`、`trustc-operatorattr` 的排除保留，用于兼容旧工具链。
