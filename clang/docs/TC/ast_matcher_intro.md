# TC AST Matcher 介绍

> 面向不了解 AST Matcher 的开发者

---

## 1. 什么是 AST？

当编译器读取一段 C 代码时，它首先把源文本转换成一棵**抽象语法树**（Abstract Syntax Tree，AST）。树上的每个节点代表一个语法元素，例如一个函数声明、一条 if 语句、一个变量定义。

```
// 源码
int add(int a, int b) { return a + b; }

// AST（示意）
FunctionDecl 'add' 'int (int, int)'
├── ParmVarDecl 'a' 'int'
├── ParmVarDecl 'b' 'int'
└── CompoundStmt
    └── ReturnStmt
        └── BinaryOperator '+'
            ├── DeclRefExpr 'a'
            └── DeclRefExpr 'b'
```

Clang 将完整的 AST 暴露给外部工具，这是它区别于大多数编译器的核心能力之一。

---

## 2. 什么是 AST Matcher？

**AST Matcher** 是 Clang 提供的一套"查询语言"，让你用简洁的声明式代码描述"我想找哪种 AST 节点"，而不必手写遍历 AST 的循环代码。

### 类比

如果把 AST 比作一个大型 XML 文档，AST Matcher 就类似 XPath——你写一个"模式"，它帮你找到所有匹配的节点。

### 一个直观的例子

假设想找出代码里所有名字叫 `foo` 的函数声明：

```cpp
// 手写遍历（繁琐）
for (auto *D : TU->decls()) {
  if (auto *FD = dyn_cast<FunctionDecl>(D))
    if (FD->getName() == "foo")
      /* 处理 */;
}

// 用 AST Matcher（简洁）
functionDecl(hasName("foo"))
```

Matcher 可以任意组合、嵌套，例如"找出所有在 foo 函数内部、返回类型是 int 的 lambda"只需要把对应的 matcher 串联起来。

---

## 3. AST Matcher 的用途

AST Matcher 是 Clang 生态里众多工具的基础：

| 工具 | 用途 |
|------|------|
| **clang-tidy** | 静态代码检查（基于 Matcher 描述"坏的代码模式"） |
| **clang-refactor** | 代码自动重构 |
| **自定义分析器** | 安全审计、规范检查、代码统计 |
| **单元测试** | 验证编译器自身生成了正确的 AST |

对于 TC 来说，AST Matcher 的意义在于：未来基于 TC 的静态分析工具（如所有权检查、Safe Zone 违规检测）可以用简洁的 Matcher 表达检查逻辑，而不用重复实现 AST 遍历。

---

## 4. Matcher 的两种类型

### 4.1 节点 Matcher（Node Matcher）

用于匹配特定类型的 AST 节点，是一切 Matcher 的起点。

```cpp
functionDecl(...)    // 匹配函数声明
varDecl(...)         // 匹配变量声明
recordDecl(...)      // 匹配 struct/union 声明
```

### 4.2 窄化 Matcher（Narrow Matcher）

在已匹配的节点上进一步过滤，描述节点需要满足的属性。

```cpp
// 找出所有名叫 "add" 的函数声明
functionDecl(hasName("add"))

// 找出所有返回类型是 int 的函数声明
functionDecl(returns(asString("int")))

// 组合：名叫 "add" 且返回 int
functionDecl(hasName("add"), returns(asString("int")))
```

---

## 5. TC 新增了哪些 AST 节点？

TC 在标准 C 的基础上引入了多项语言特性，每项特性都对应新的 AST 节点类型。

### 5.1 新增声明节点（Decl）

| 节点类 | 对应的 TC 语法 | 说明 |
|--------|----------------|------|
| `TCMethodDecl` | `void struct S::foo(This* this)` | TC 成员函数声明 |
| `TraitDecl` | `_Trait Shape { ... };` | Trait 接口定义 |
| `ImplTraitDecl` | `_Impl _Trait T for S;` | Trait 实现声明 |
| `TraitTemplateDecl` | `_Trait Foo<T> { ... };` | 泛型 Trait 模板 |
| `TraitTemplateSpecializationDecl` | `_Trait Foo<int>` 被使用时 | 泛型 Trait 的具体化 |

### 5.2 新增语句/表达式节点（Stmt/Expr）

| 节点类 | 对应的 TC 语法 | 说明 |
|--------|----------------|------|
| `SafeStmt` | `_Safe ;` 或 `_Unsafe ;` | 安全区/非安全区语句 |
| `AwaitExpr` | `_Await g()` | 异步等待表达式 |
| `SafeExpr` | `_Safe(expr)` | 安全区表达式包装 |

### 5.3 现有节点的 TC 属性扩展

TC 并非所有语言特性都要新增节点，部分特性是在现有节点上增加属性：

| 现有节点 | 新增属性/方法 | 说明 |
|---------|-------------|------|
| `FunctionDecl` | `isAsyncSpecified()` | 是否声明为 `_Async` |
| `FunctionDecl` | `getSafeZoneSpecifier()` | 是否声明为 `_Safe`/`_Unsafe` |
| `QualType` | `isOwnedQualified()` | 类型是否带 `_Owned` 限定 |
| `QualType` | `isBorrowQualified()` | 类型是否带 `_Borrow` 限定 |
| `RecordDecl` | `hasOwnedFields()` | struct 是否含 `_Owned` 字段 |
| `RecordDecl` | `hasBorrowFields()` | struct 是否含 `_Borrow` 字段 |
| `TagDecl` | `isTrait()` | 是否为 Trait 类型（`TTK_Trait`） |

---

## 6. 我们新增了哪些 Matcher？

围绕上述 TC 节点，我们在 `ASTMatchers.h` 中新增了 **29 个 Matcher**，分为两组。

### 6.1 节点 Matcher（8 个）

这些 Matcher 是查询的"入口"，用于选中特定类型的 TC 节点：

```cpp
tcMethodDecl()                      // 匹配 TC 成员函数
traitDecl()                          // 匹配 _Trait 声明
implTraitDecl()                      // 匹配 _Impl _Trait 声明
traitTemplateDecl()                  // 匹配泛型 _Trait 模板
traitTemplateSpecializationDecl()    // 匹配泛型 _Trait 具体化
safeStmt()                           // 匹配 _Safe/_Unsafe 语句
awaitExpr()                          // 匹配 _Await 表达式
safeExpr()                           // 匹配 _Safe(expr) 表达式
```

### 6.2 窄化 Matcher（21 个）

这些 Matcher 用于在已选中的节点上进一步过滤属性：

**函数/方法属性：**
```cpp
isAsyncSpecified()       // 函数是否为 _Async
hasSafeZone()            // 函数是否声明为 _Safe void f()
hasUnsafeZone()          // 函数是否声明为 _Unsafe void f()
isFunctionLikeMacro()    // 是否带 function_like_macro 属性
hasTCOperatorAttr()     // 是否带 operator 重载属性
```

**成员函数属性：**
```cpp
hasThisParam()           // 成员函数是否有 this 参数（实例方法）
isTCDestructor()        // 是否为 TC 析构函数 ~T(T this)
hasExtendedType(m)       // 成员函数的扩展类型是否满足 m
```

**Trait/Impl 属性：**
```cpp
forTrait(m)              // _Impl 所实现的 _Trait 是否满足 m
isTCTrait()             // TagDecl 是否为 _Trait 类型
```

**Safe Zone 属性：**
```cpp
isSafeZone()             // SafeStmt 是否为 _Safe 区
isUnsafeZone()           // SafeStmt 是否为 _Unsafe 区
```

**所有权/借用属性：**
```cpp
hasOwnedType()           // 变量/字段类型是否带 _Owned
hasBorrowType()          // 变量/字段类型是否带 _Borrow
hasOwnedFields()         // struct 是否含 _Owned 字段
hasBorrowFields()        // struct 是否含 _Borrow 字段
```

**类型属性：**
```cpp
hasTraitType()           // 变量类型是否为 _Trait 类型或 _Trait 指针
hasTraitPointerType()    // 变量类型是否为 _Trait 指针（胖指针）
isTCGenericRecord()     // RecordDecl 是否为泛型 struct 的具体化实例
```

### 6.3 使用示例

以下是几个组合使用 Matcher 的例子，展示实际查询能力：

```cpp
// 查找所有带 _Owned 字段的 struct
recordDecl(hasOwnedFields())

// 查找所有实现了名为 "Shape" 的 _Trait 的 _Impl 声明
implTraitDecl(forTrait(traitDecl(hasName("Shape"))))

// 查找所有 _Unsafe 区块内声明的 _Owned 变量（潜在危险操作）
varDecl(hasOwnedType(), hasAncestor(safeStmt(isUnsafeZone())))

// 查找所有 _Async 函数中的 _Await 表达式
awaitExpr(hasAncestor(functionDecl(isAsyncSpecified())))

// 查找具有扩展类型 "S" 的 TC 成员函数中的析构函数
tcMethodDecl(isTCDestructor(),
              hasExtendedType(hasDeclaration(recordDecl(hasName("S")))))
```

---

## 7. 单元测试简介

新增的 Matcher 配有对应的单元测试，位于：

```
clang/unittests/ASTMatchers/
├── ASTMatchersNodeTest.cpp      ← 节点 Matcher 测试（TCNodeMatcherTest）
├── ASTMatchersNarrowingTest.cpp ← 窄化 Matcher 测试（TCNarrowMatcherTest）
└── ASTMatchersTest.h            ← 测试工具函数（含 TC 辅助函数）
```

### 7.1 TC 测试的特殊性

标准 Clang 测试通过 `TEST_P` 宏在多种语言模式（C89/C99/C++11 等）下参数化运行。TC 模式不在这个集合里，因此 TC 测试使用独立的 `TEST` 宏，且**必须用 `.tc` 文件扩展名**触发 TC 模式：

```cpp
// 标准 Clang 测试（参数化，跑多种语言）
TEST_P(ASTMatchersTest, SomeCppMatcher) { ... }

// TC 测试（独立，只跑 TC 模式）
TEST(TCNodeMatcherTest, TraitDecl) { ... }
```

### 7.2 测试工具函数

在 `ASTMatchersTest.h` 中为 TC 测试提供了两个辅助函数：

```cpp
// 断言：给定代码中能找到 matcher 匹配
matchesTC("_Trait Shape {};", traitDecl(hasName("Shape")))

// 断言：给定代码中找不到 matcher 匹配
notMatchesTC("struct Foo {};", traitDecl())
```

这两个函数内部会把代码当作 `.tc` 文件编译，从而自动开启 TC 编译模式。

### 7.3 测试结构

每个测试通常包含一正一反两个断言：

```cpp
TEST(TCNarrowMatcherTest, HasOwnedType) {
  // 正例：带 _Owned 的变量能匹配
  EXPECT_TRUE(matchesTC(
      "void f(void) { int* _Owned p = (int* _Owned)nullptr; }",
      varDecl(hasOwnedType())));

  // 反例：不带 _Owned 的变量不匹配
  EXPECT_TRUE(notMatchesTC(
      "void f(void) { int* p = (int*)0; (void)p; }",
      varDecl(hasOwnedType())));
}
```

正反两个断言结合，同时验证了"应该匹配的确实匹配"和"不应该匹配的确实不匹配"，避免误判。

### 7.4 所有 TC 测试用 `#if ENABLE_TC` 包裹

由于 TC 是可选特性，所有 TC 相关测试都包含在编译条件中，确保非 TC 构建不受影响：

```cpp
#if ENABLE_TC
TEST(TCNodeMatcherTest, TraitDecl) { ... }
TEST(TCNarrowMatcherTest, HasOwnedType) { ... }
// ... 共 22 个测试（8 节点 + 14 窄化）
#endif // ENABLE_TC
```

---

## 8. 总结

| 方面 | 内容 |
|------|------|
| **AST Matcher 是什么** | 查询 Clang AST 的声明式 API，类似 XPath |
| **用途** | 静态分析、代码重构、编译器测试 |
| **TC 新增节点** | 5 个 Decl 节点 + 3 个 Stmt/Expr 节点 + 多个现有节点属性扩展 |
| **我们新增的 Matcher** | 8 个节点 Matcher + 21 个窄化 Matcher，共 29 个 |
| **单元测试** | 22 个测试用例，分布在 NodeTest 和 NarrowingTest 两个文件，用 `#if ENABLE_TC` 隔离 |

如需深入了解实现细节，可参考：
- `clang/docs/TC/ast_matcher_develop.md` — 设计文档
- `clang/include/clang/ASTMatchers/ASTMatchers.h` — Matcher 声明与文档注释
- Clang 官方文档：[AST Matcher Reference](https://clang.llvm.org/docs/LibASTMatchersReference.html)

---

## 9. 已知覆盖边界与待补充方向

29 个 Matcher 覆盖了 TC 新增特性的所有语法**入口**，但部分场景的精细查询能力尚不完整，记录如下供后续迭代参考。

### 9.1 泛型 struct 模板定义入口缺失

`isTCGenericRecord()` 仅能匹配泛型 struct 的**实例化节点**（如 `struct Foo<int>`），无法匹配**模板定义本身**（`struct Foo<T>`）。两者在 AST 中是不同的节点类型：

| 代码 | AST 节点类型 | 当前是否可查询 |
|------|------------|-------------|
| `struct Foo<T> {}` | `ClassTemplateDecl` | 无专用 TC Matcher |
| `struct Foo<int>*` 被使用时 | `ClassTemplateSpecializationDecl` | `isTCGenericRecord()` ✓ |

**待补充**：新增 `isTCGenericTemplate()` 用于匹配泛型 struct 的模板定义节点。

### 9.2 `safeExpr` / `awaitExpr` 缺乏窄化 Matcher

`safeExpr()` 和 `awaitExpr()` 目前只有**节点 Matcher**，无法对内部子表达式做属性过滤。例如，想查询"被 `_Await` 的表达式返回类型是 `int`"，只能通过 `hasDescendant()` 等通用 Matcher 间接实现，表达能力有限。

**待补充**：视场景需要，为两者增加 `hasAwaitOperand(m)`、`hasSafeOperand(m)` 等窄化 Matcher。

### 9.3 `this` 参数的限定符无法精细过滤

`hasThisParam()` 只检查"TC 成员函数是否存在 `this` 参数"，无法区分 `this` 的类型限定符：

```cpp
void struct S::read(This* this)   { }  // this 是裸指针
~S(This this)                     { }  // this 是值类型（析构函数）
```

上述两种函数都能被 `tcMethodDecl(hasThisParam())` 匹配，但无法进一步区分。

**待补充**：新增 `hasThisQualifier(m)` 接受类型 Matcher，对 `this` 参数的具体类型做进一步过滤。

### 9.4 泛型 Trait 实现的模板参数过滤

`forTrait(m)` 可以查询 `_Impl` 所实现的是哪个 `_Trait`，但当 Trait 带模板参数时（如 `_Impl _Trait Shape<int> for S`），无法进一步过滤具体的模板参数，导致无法区分"实现了 `Shape<int>`"和"实现了 `Shape<float>`"的 `_Impl` 声明。

**待补充**：新增 `hasTraitTemplateArg(N, m)` 对 Trait 实例化的第 N 个模板参数做匹配。

---

> 以上空白均不影响当前阶段的基础静态分析需求；可在具体安全检查场景落地后，按需补充对应 Matcher。详细实现方案见 `clang/docs/TC/ast_matcher_develop.md` 第 10 节。
