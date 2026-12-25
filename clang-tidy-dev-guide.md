# clang-tidy 开发指南（TrustC 定制检查）

面向要在本仓库里新增或维护 `trustc-*` / `tc-*` 检查的同学。目标是把“clang-tidy 在 LLVM
里怎么跑、matcher 和 checker 各自负责什么、一条规则怎么从零加进来”讲清楚，最后附上我们
已经开发的 matcher 与 checker 清单。

阅读顺序建议：1 → 2 → 3 → 4，第 5 节当作索引，第 6 节是动手时的 checklist。

---

## 1. clang-tidy 在 LLVM 里是怎么跑起来的

### 1.1 位置与构建单元

clang-tidy 不属于 clang 本体，而在 `clang-tools-extra/clang-tidy/`：

```
clang-tools-extra/clang-tidy/
├── ClangTidy.{h,cpp}                  # 运行框架：Options、Context、ASTConsumer、runClangTidy
├── ClangTidyCheck.{h,cpp}             # 所有检查器的基类
├── ClangTidyModule.{h,cpp}            # 模块注册（把一组检查器打包）
├── ClangTidyModuleRegistry.h          # 全局注册表
├── ClangTidyForceLinker.h             # 静态库链接锚点
├── ClangTidyDiagnosticConsumer.{h,cpp}# 诊断收集、去重、NOLINT、输出
├── tool/ClangTidyMain.cpp             # 命令行入口
├── trustc/                            # 我们的 TrustC 检查（20 条）
└── tc/                                # 上游新增的 TC 检查（3 条）
```

构建上，每个模块是一个静态库（`clangTidyTrustcModule`），由
`clang-tidy/CMakeLists.txt` 里的 `add_subdirectory(trustc)` 引入，并在
`ClangTidyForceLinker.h` 里加一个 anchor：否则链接器会因为“没人引用”把整个模块丢掉，
表现就是 `--list-checks` 里一条都看不到。

### 1.2 一次运行的关键步骤

```
clang-tidy 可执行文件
  └─ clang::tidy::clangTidyMain()                      tool/ClangTidyMain.cpp
       ├─ 解析命令行 / 加载 .clang-tidy / -config=…     ClangTidyOptionsProvider
       ├─ 读取编译数据库或命令行参数                    ClangTool
       └─ runClangTidy()                               ClangTidy.cpp:507
            └─ 对每个翻译单元：
                 ClangTidyASTConsumerFactory::createASTConsumer()   ClangTidy.cpp:388
                   ├─ CheckFactories->createChecks(&Context)        ClangTidy.cpp:478
                   │    └─ 每个注册过的检查器 new 一个实例
                   ├─ 依次调用 check->registerMatchers(&Finder)
                   └─ 返回 ClangTidyASTConsumer
                 ├─ MatchFinder 遍历 AST（HandleTranslationUnit）
                 │    └─ 命中后回调 check->check(Result)
                 │         └─ diag(...) → ClangTidyDiagnosticConsumer
                 └─ 收尾：过滤、去重、打印 / 应用 FixIt
```

几个必须知道的事实：

1. **每个翻译单元都会新建一份检查器实例**。所以检查器里不要用文件级 `static` 容器攒状态
   —— 那会跨文件串味，而且旧 AST 节点被释放后还可能悬垂。`tc-access-specific-type` 曾经
   就踩过这个坑（现已改为实例成员）。
2. **本版本没有 `onStartOfTranslationUnit()` 钩子**。`ClangTidyCheck` 只提供四个可重写点：
   `registerPPCallbacks`、`registerMatchers`、`check`、`storeOptions`
   （`ClangTidyCheck.h:90/108/112/132`）。需要“整文件统计”时，用
   `translationUnitDecl()` 匹配一次、在回调里遍历，别指望钩子。
3. **启用哪些规则由 `-checks` 的 glob 决定**，不是“注册了就跑”。默认只跑默认集合；
   我们的规则要用 `-checks='-*,trustc-*'` 或 `--list-checks` 配合。
4. **规则与文件后缀无关，只与 AST 有关**。驱动按后缀决定语言（`.tc` / `.th` 被识别为 TC
   源文件，`.cbs` / `.hbs` 在旧工具链里是同一角色），之后的 AST 是同一套；检查器按 AST
   匹配，不按文件名匹配。所以 `trustc-*` 规则对 `.tc`、`.th` 一样生效（实测：
   `.tc` 和 `.th` 里的 `_Safe` 裸指针参数都会被 `trustc-safeunsafetype` 报出来）。
5. **诊断级别由 `diag` 的第三个参数决定**，默认 Warning。规则写死 `Note` 而没有前置
   Warning 时，clang-tidy 不会单独显示它——`tc-add-new-field` 里那条孤立的 `"no need"`
   就是这样“消失”的。

### 1.3 模块注册表

```cpp
// trustc/TrustcTidyModule.cpp（节选）
class TrustcModule : public ClangTidyModule {
  void addCheckFactories(ClangTidyCheckFactories &CheckFactories) override {
    CheckFactories.registerCheck<SafenoincdecCheck>("trustc-safenoincdec");
    // ……
  }
};
static ClangTidyModuleRegistry::Add<TrustcModule> X("trustc-module", "Add trustc checks.");
volatile int TrustcModuleAnchorSource = 0;   // 配合 ClangTidyForceLinker.h 防止被链接器丢弃
```

`registerCheck<T>(name)` 负责“实例化工厂 + 绑定规则名”，规则名就是用户
`-checks=` 里写的那个字符串。

---

## 2. Matcher：用模式描述 AST

### 2.1 两类 matcher

| 类型 | 作用 | 例子 |
|---|---|---|
| 节点 matcher | 把某个 AST 节点类型变成可匹配对象 | `tcMethodDecl()`、`safeStmt()`、`awaitExpr()` |
| 窄化 matcher（narrowing） | 在某个节点类型的匹配上追加条件 | `hasThisParam()`、`hasSafeZone()`、`hasExtendedType(...)` |

它们可以任意嵌套组合：`tcMethodDecl(hasThisParam())`、`functionDecl(hasSafeZone())`。

### 2.2 自定义 matcher 的三种宏

```cpp
// 无参数：只看节点自身
AST_MATCHER(FunctionDecl, isAsyncSpecified) { return Node.isAsyncSpecified(); }

// 带一个参数：参数可以是 matcher、字符串、枚举
AST_MATCHER_P(TCMethodDecl, hasExtendedType, internal::Matcher<QualType>, InnerMatcher)

// 变参 / 多参数
AST_MATCHER_P2(CXXNewExpr, hasPlacementArg, unsigned, Index,
               internal::Matcher<Expr>, InnerMatcher)
```

匹配失败返回 `false`；可以在 matcher 体内用 `Finder->addMatcher(...)` 吗？不行——matcher
只做判断，遍历由 `MatchFinder` 负责。

### 2.3 绑定与取回

```cpp
Finder->addMatcher(
    unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")))
        .bind("incdec"),
    this);

// 回调里按名字取
const auto *Op = Result.Nodes.getNodeAs<UnaryOperator>("incdec");
```

`bind` 的名字只在同一次匹配内有效；多节点匹配时可以绑多个名字，在回调里分别取。

### 2.4 常用组合与注意点

- `hasAncestor(m)` / `hasDescendant(m)`：向上/向下找；注意这是“是否存在”，不是“最近”。
- `unless(m)`：排除；`anyOf/ allOf`：组合。
- `hasType(...)`、`qualType(...)`、`isExpansionInSystemHeader()`：类型与来源过滤。
- 遍历方式（`TraversalKind`）：默认 `TK_AsIs`，会看到隐式节点；想只看源码里写出来的
  东西用 `TK_IgnoreUnlessSpelledInSource`（clang-tidy 提供 `traverse()` 辅助）。
- **匹配回调的触发顺序是“内层先、外层后”**（后序）。这一点影响设计：如果你先把“内层”
  节点记进容器、再指望“外层”命中时容器已就绪，逻辑通常是反的
  （`tc-access-specific-type` 的两阶段收集就栽在这里）。

### 2.5 TrustC 新增的 matcher

本仓库在 `clang/include/clang/ASTMatchers/ASTMatchers.h` 的 `#if ENABLE_TC` 段落里新增了
TC 专用 matcher（`clang/lib/ASTMatchers/…` 里是动态注册）。**节点 matcher**（声明处附近）：

| matcher | 对应节点 | 用途 |
|---|---|---|
| `tcMethodDecl()` | `TCMethodDecl` | TC 成员函数（含基本类型扩展方法） |
| `traitDecl()` | `TraitDecl` | `_Trait` 定义 |
| `implTraitDecl()` | `ImplTraitDecl` | `_Impl _Trait X for T` |
| `safeStmt()` | `SafeStmt` | `_Safe { }` / `_Unsafe { }` 块 |
| `awaitExpr()` | `AwaitExpr` | `_Await expr` |
| `safeExpr()` | `SafeExpr` | 安全表达式包装 |

**窄化 matcher**：

| matcher | 适用节点 | 用途 |
|---|---|---|
| `isAsyncSpecified()` | FunctionDecl | 是否 `_Async` |
| `hasSafeZone()` / `hasUnsafeZone()` | FunctionDecl | 是否 `_Safe` / `_Unsafe` 函数 |
| `isSafeZone()` / `isUnsafeZone()` | SafeStmt | 块是 `_Safe` 还是 `_Unsafe` |
| `hasThisParam()` | TCMethodDecl | 是否识别出 `this` 参数 |
| `isTCDestructor()` | TCMethodDecl | 是否 TC 析构函数 |
| `hasExtendedType(m)` | TCMethodDecl | 扩展的目标类型 |
| `isTCTrait()` | TagDecl | 是否 `_Trait` |
| `forTrait(m)` | ImplTraitDecl | `_Impl` 关联的 `_Trait` |
| `hasOwnedType()` / `hasBorrowType()` | ValueDecl | 类型带 `_Owned` / `_Borrow` |
| `hasOwnedFields()` / `hasBorrowFields()` | RecordDecl | 记录里是否含 `_Owned` / `_Borrow` 字段 |
| `hasTraitType()` / `hasTraitPointerType()` | ValueDecl | 是否 `_Trait` 类型 / 其指针 |
| `isTCGenericRecord()` | RecordDecl | 泛型记录实例化 |
| `hasTCOperatorAttr()` | FunctionDecl | 是否带 `__attribute__((operator …))` |
| `isFunctionLikeMacro()` | FunctionDecl | 是否 function-like macro |

写新 matcher 时注意：TC 的 AST 节点有些**不是** clang 原生的子类（例如泛型记录在
`ClassTemplateDecl` 下的 templated decl 只是 `RecordDecl`，不是 `CXXRecordDecl`），
用 `cast<>` 会炸，要用 `dyn_cast<>` 并判空。

---

## 3. Checker：把匹配变成诊断

### 3.1 最小骨架

```cpp
// FooCheck.h
class FooCheck : public ClangTidyCheck {
public:
  FooCheck(StringRef Name, ClangTidyContext *Context)
      : ClangTidyCheck(Name, Context) {}
  void registerMatchers(ast_matchers::MatchFinder *Finder) override;
  void check(const ast_matchers::MatchFinder::MatchResult &Result) override;
};
```

```cpp
// FooCheck.cpp
void FooCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(functionDecl(hasSafeZone()).bind("fd"), this);
}

void FooCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *FD = Result.Nodes.getNodeAs<FunctionDecl>("fd");
  if (!FD) return;
  SourceLocation Loc = FD->getLocation();
  if (Loc.isInvalid() ||
      Result.Context->getSourceManager().isInSystemHeader(Loc))
    return;                      // 系统头文件里的东西一律不报
  diag(Loc, "'_Safe' function should ...");
}
```

### 3.2 配置项

```cpp
FooCheck::FooCheck(StringRef Name, ClangTidyContext *Context)
    : ClangTidyCheck(Name, Context),
      Threshold(Options.get("Threshold", 3)) {}      // 读配置，第二参是默认值

void FooCheck::storeOptions(ClangTidyOptions::OptionMap &Opts) {
  Options.store(Opts, "Threshold", Threshold);       // 让 --dump-config 能看见
}
```

用户可以写在 `.clang-tidy` 里，也可以用 `-config='{CheckOptions: [{key: foo-check.Threshold, value: 5}]}'`。
注意 `Options.get` 的默认值类型决定返回值类型，`false` 得到 `bool`、`3` 得到 `int`。

### 3.3 诊断、级别与 FixIt

```cpp
diag(Loc, "message with %0") << SomeString;                  // 默认 Warning
diag(Loc, "note with %0", DiagnosticIDs::Note) << X;
diag(Loc, "insert field") << FixItHint::CreateInsertion(Loc, "int x;");
```

- 只报 Warning/Error 才有意义；孤立 Note 不会单独显示（见 1.2 第 4 条）。
- 位置优先用“用户能看懂的点”：运算符用 `getOperatorLoc()`、声明用 `getLocation()`。
- 提供 FixIt 的规则，文档里的“Offers fixes”才该标 Yes。

---

## 4. 组合示例：三条规则，三种粒度

### 4.1 纯 matcher 就能定性：`trustc-safenoincdec`

```cpp
void SafenoincdecCheck::registerMatchers(MatchFinder *Finder) {
  Finder->addMatcher(
      unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")))
          .bind("incdec"),
      this);
}

void SafenoincdecCheck::check(const MatchFinder::MatchResult &Result) {
  const auto *Op = Result.Nodes.getNodeAs<UnaryOperator>("incdec");
  if (!Op) return;
  SourceLocation Loc = Op->getOperatorLoc();
  if (Loc.isInvalid() || Result.Context->getSourceManager().isInSystemHeader(Loc)) return;

  DynTypedNode Node = DynTypedNode::create(*Op);
  if (!isInSafeZone(Node, *Result.Context)) return;   // 额外判断：向上找最近的 _Safe/_Unsafe

  if (Op->isIncrementOp())
    diag(Loc, "'++' operator is not allowed in safe zone");
  else
    diag(Loc, "'--' operator is not allowed in safe zone");
}
```

测试（`test/clang-tidy/checkers/trustc/safe-no-incdec.tc`）：

```
// RUN: %check_clang_tidy %s trustc-safenoincdec %t

_Safe void f(void) {
  int v = 0;
  v++;
  // CHECK-MESSAGES: :[[@LINE-1]]:3: warning: '++' operator is not allowed in safe zone [trustc-safenoincdec]
}
```

要点：matcher 只筛出“所有自增自减”，真正的“在不在安全区”交给回调里的父节点遍历
——这是最常见的一种组合：**matcher 做语法粗筛，checker 做语义精判**。

### 4.2 需要类型 API：`trustc-nonnullcompare`

（下为节选，省去 include 与空指针判断函数。）

“指针是否为 `_Nonnull`”不是 AST 结构，而是类型属性；`nullptr`/`0` 也要用 API 判断：

```cpp
Finder->addMatcher(binaryOperator(hasAnyOperatorName("==", "!=")).bind("cmp"), this);

// check():
const Expr *Operand = nullptr;
if (isNullConstant(BO->getLHS(), Ctx)) Operand = BO->getRHS();
else if (isNullConstant(BO->getRHS(), Ctx)) Operand = BO->getLHS();
if (!Operand) return;

llvm::Optional<NullabilityKind> Kind = Operand->getType()->getNullability(Ctx);
if (!Kind || *Kind != NullabilityKind::NonNull) return;

diag(BO->getOperatorLoc(), "pointer declared '_Nonnull' is compared against null; "
                          "the comparison is always %0")
    << (BO->getOpcode() == BO_NE ? "true" : "false");
```


**示例（可复制运行）** —— `nonnull_demo.tc`：

```c
void compare(int *_Nonnull p) {
  if (p == nullptr) { }   // 恒假：指针声明为非空
  if (p != nullptr) { }   // 恒真
}

void nullable_ok(int *_Nullable q) {
  if (q == nullptr) { }   // 可空指针，正常判空
}
```

```bash
$ clang-tidy nonnull_demo.tc -checks='-*,trustc-nonnullcompare' -- -nostdinc++
```

```text
2 warnings generated.
nonnull_demo.tc:2:9: warning: pointer declared '_Nonnull' is compared against null; the comparison is always false [trustc-nonnullcompare]
nonnull_demo.tc:3:9: warning: pointer declared '_Nonnull' is compared against null; the comparison is always true [trustc-nonnullcompare]
```

讲法：matcher 只负责筛出“所有 `==` / `!=`”；“左边是不是 `_Nonnull`”“另一边是不是空指针
常量”都要靠类型 API，所以判定必须放在 `check()`。可空指针那一行不报，说明规则不是
“见到 null 就报”，而是只报自相矛盾的比较。

### 4.3 需要整文件状态：`trustc-basictypeextmethod`

（下为节选，省略了枚举与去重细节。）

规则是“同一基础类型扩展的方法数达到 3 个才提示”，单个方法不足以判断。做法是匹配
翻译单元一次，在回调里自己统计：

```cpp
Finder->addMatcher(translationUnitDecl().bind("tu"), this);

// check():
llvm::MapVector<QualType, SmallVector<const TCMethodDecl *, 4>> ByType;
for (const Decl *D : Result.Context->getTranslationUnitDecl()->decls()) {
  const auto *MD = dyn_cast<TCMethodDecl>(D);
  if (!MD) continue;
  QualType ET = MD->getExtendedType();
  if (ET.isNull() || !ET.getCanonicalType()->isBuiltinType()) continue;
  ByType[ET.getCanonicalType()].push_back(MD);
}
for (const auto &Entry : ByType) {
  if (Entry.second.size() < 3) continue;
  for (const TCMethodDecl *MD : Entry.second)
    diag(MD->getLocation(), "consider organizing basic type member functions into a _Trait");
}
```

**示例（可复制运行）** —— `basic_demo.tc`：

```c
void int::add_one(int *this) { *this = *this + 1; }   // 第 1 个 int 扩展
void int::sub_one(int *this) { *this = *this - 1; }   // 第 2 个
void int::mul_two(int *this) { *this = *this * 2; }   // 第 3 个

void float::scale(float *this) { *this = *this * 2.0f; }   // 只有 1 个，不报

struct Counter { int count; };
void struct Counter::inc(struct Counter *this) { this->count = this->count + 1; }
```

```bash
$ clang-tidy basic_demo.tc -checks='-*,trustc-basictypeextmethod' -- -nostdinc++
```

```text
3 warnings generated.
basic_demo.tc:1:11: warning: consider organizing basic type member functions into a _Trait [trustc-basictypeextmethod]
basic_demo.tc:2:11: warning: consider organizing basic type member functions into a _Trait [trustc-basictypeextmethod]
basic_demo.tc:3:11: warning: consider organizing basic type member functions into a _Trait [trustc-basictypeextmethod]
```

讲法：规则是“计数型”——单个方法不构成问题，`int` 到 3 个才提示；`float` 只有 1 个、
自定义 `Counter` 不是基础类型，都不报。这正说明 matcher 只能给出“每个方法”，
“同一类型有几个”的统计只能放在 `check()` 里做。

> 这三条正好对应三种实现成本：纯 matcher → matcher + 局部判定 → matcher + 全文件统计。
> 新规则先往最左边靠，确实需要再往右走。

---


## 5. 我们为 TrustC 开发的 matcher 与 checker

### 5.1 matcher

见 2.5 的两张表：6 个节点 matcher、19 个窄化 matcher（表里按用途合并了几行），全部在
`clang/include/clang/ASTMatchers/ASTMatchers.h` 的 `ENABLE_TC` 段
（约 7845–8061 行）与节点声明处（约 1349–1370、2522–2535 行）。

### 5.2 checker：20 条 `trustc-*`

| 规则 | 检测内容 | 主要依赖 |
|---|---|---|
| `trustc-safeinitvar` | 安全区内变量声明未初始化 | `hasSafeZone`、父节点遍历 |
| `trustc-safenogoto` | 安全区内 `goto` / 标签 | `isSafeZone`、父节点遍历 |
| `trustc-safenoincdec` | 安全区内 `++` / `--` | 同左 |
| `trustc-safenomutateglobal` | 安全区内写全局变量 | 同左 + `hasGlobalStorage` |
| `trustc-safevolatile` | 安全区内 `volatile` 变量 | `isVolatileQualified` |
| `trustc-saferecursion` | `_Safe` 函数直接自递归 | `hasSafeZone` + 自定义遍历 |
| `trustc-safeunsafetype` | `_Safe` 签名含不安全类型（含 struct 递归） | `hasSafeZone`、`isOwnedQualified` |
| `trustc-unsafeblocksize` | `_Unsafe` 块语句数 > 3 | `isUnsafeZone` |
| `trustc-basictypeextmethod` | 基础类型扩展方法过多（≥3） | `tcMethodDecl`、`getExtendedType` |
| `trustc-noptrextmethod` | 为指针类型扩展成员函数 | `tcMethodDecl` |
| `trustc-nocvmethod` | 为 cv 限定类型扩展成员函数 | `tcMethodDecl` |
| `trustc-destructorextraparams` | 析构函数带多余参数 | `isTCDestructor` |
| `trustc-thisparamname` | 首参类型等于扩展类型但未命名 `this` | `hasThisParam`、`hasExtendedType` |
| `trustc-traitmethodcount` | `_Trait` 方法数 > 5 | `traitDecl` |
| `trustc-genericnaming` | 泛型参数名单字符 | `isTCGenericRecord` |
| `trustc-genericunusedparam` | 泛型参数未出现在签名/字段 | `functionTemplateDecl` / `classTemplateDecl` |
| `trustc-asyncnoawait` | `_Async` 调用未 `_Await` | `awaitExpr`、`_Future*` 约定 |
| `trustc-discardedawait` | `_Await` 结果被丢弃 | `awaitExpr` |
| `trustc-multiborrow` | 多级 `_Borrow` 指针 | `hasBorrowType` |
| `trustc-nonnullcompare` | `_Nonnull` 指针与 null 比较（恒真/恒假） | `getNullability` |

### 5.3 checker：3 条 `tc-*`（同一个 TC 改名批次引入的第二个模块）

`tc/` 与 `trustc/` **是同一套 TC 定制检查的两个模块**，都来自 2026-10-26 的改名提交
`511a22e "Rename TrustC compiler interfaces to tc and .tc"`（同一次提交把 `.cbs` 改成
`.tc`、BCS 接口改成 TC 接口）。区别只在模块名与规则前缀：

- `trustc/`：18 条风格/安全规则，前缀 `trustc-`；
- `tc/`：3 条偏工程配置的规则，前缀 `tc-`，只用原生 clang matcher，目标类型由配置项给出。

两套 ID 不重叠，因此 `-checks='-*,trustc-*'` **不会**选中 `tc-*`；要一起用必须写成
`-*,trustc-*,tc-*`。

| 规则 | 检测内容 | 配置项 |
|---|---|---|
| `tc-access-specific-type` | 访问配置中列出的字段类型 | `TargetTypes`、`AvoidCalls`、`AvoidFuncs`、`CheckLoadOnly` |
| `tc-add-new-field` | 缺少 `__<field>_DBID` 伴生字段（带 FixIt） | `TargetStructs` |
| `tc-explicit-cast` | 与配置类型之间的 C 风格显式转换 | `TargetStructs` |

按主题看：安全区 8 条、成员函数/扩展方法 5 条、泛型 2 条、`_Trait` 1 条、
异步 2 条、借用 1 条、其余 1 条；另有 `tc-*` 3 条。

---

## 6. 新增一条规则的 checklist

1. **先确认它不该由 Sema 做**。手册里说“编译错误”的规则，clang-tidy 再做就是重复
   （我们删掉 `trustc-operatorattr` 就是因为它只能在前端已经报错的代码上响）。
2. **找 matcher**：先看 2.5 的表里有没有现成的；没有就按 2.2 加一个，注意 TC 节点的
   继承关系（`dyn_cast` 而非 `cast`）。
3. **写规则**：`.h` 放类声明与文档注释，`.cpp` 放 `registerMatchers` 和 `check`。
   每个 `check` 开头都要：取节点 → 判空 → 跳过系统头文件。
4. **注册三件套**：`trustc/CMakeLists.txt` 加源文件；`TrustcTidyModule.cpp` 加 include 与
   `registerCheck<...>("trustc-xxx")`；不需要别的接线（模块级的 anchor 已有）。
5. **写测试**：`test/clang-tidy/checkers/trustc/xxx.tc`，包含违规与合规两类样例。
   列号不确定时用 `{{[0-9]+}}` 兜住；只做负向断言时记得至少写一条 `CHECK-MESSAGES`，
   否则 `check_clang_tidy` 会直接报 “CHECK-MESSAGES not found”。
6. **文档**：`docs/clang-tidy/checks/trustc/xxx.rst`、`list.rst` 一行、`ReleaseNotes.rst`
   一条，以及头文件里的一句话简介。
7. **构建与验证**：
   ```bash
   cmake -G Ninja -S llvm -B build-verify -DCMAKE_BUILD_TYPE=Release \
     -DLLVM_ENABLE_PROJECTS="clang;clang-tools-extra" -DLLVM_TARGETS_TO_BUILD=X86 \
     -DLLVM_PARALLEL_LINK_JOBS=1
   ninja -C build-verify -j 8 clang-tidy
   build-verify/bin/llvm-lit build-verify/tools/clang/tools/extra/test/clang-tidy/checkers/trustc
   ```

## 7. 踩过的坑

| 现象 | 原因 | 处理 |
|---|---|---|
| 本仓库根目录 `cmake -S .` 失败 | fork 里没有根 `CMakeLists.txt` | `cmake -S llvm -B …` |
| lit 全部失败，`FileNotFoundError: 'FileCheck'` | `check_clang_tidy.py` 直接调裸 `FileCheck`，依赖 PATH | 用构建树里的测试目录入口，或把 `build/bin` 加进 PATH |
| 规则在 `--list-checks` 里看不到 | 静态库被链接器丢弃 | 检查 `ClangTidyForceLinker.h` 的 anchor |
| 检查器崩在 `ClassTemplateDecl` 上 | TC 泛型记录的 templated decl 不是 `CXXRecordDecl` | `dyn_cast<RecordDecl>` 并判空 |
| 同一进程第二个文件结果异常 | 用了文件级 `static` 容器 | 改成检查器实例成员 |
| 规避逻辑永远不生效 | 匹配回调“内层先”，收集表还没填 | 在目标节点回调里回溯父节点，别跨回调攒状态 |
| 全量构建把机器压垮 | Debug + `-j 32` | Release + `-j 8`，`LLVM_PARALLEL_LINK_JOBS=1` |

## 8. 代码索引

| 内容 | 位置 |
|---|---|
| 框架入口 | `clang-tools-extra/clang-tidy/tool/ClangTidyMain.cpp`、`ClangTidy.cpp` |
| 检查器基类 | `clang-tools-extra/clang-tidy/ClangTidyCheck.h` |
| 模块注册 | `clang-tools-extra/clang-tidy/ClangTidyModule.h` |
| 我们的检查 | `clang-tools-extra/clang-tidy/trustc/`、`tc/` |
| 我们的测试 | `clang-tools-extra/test/clang-tidy/checkers/{trustc,tc}/` |
| 规则清单（上游维护） | `clang/docs/TC/tc_style_check_rules.md` |
| 改动记录 | `clang-tidy-chang.md`（本目录） |
