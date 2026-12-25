# TC AST Matcher 开发方案

## 1. 背景与目标

毕昇 C（TrustC）在标准 C 语言基础上引入了成员函数、泛型、_Trait、所有权/借用、Safe Zone、异步协程等语言特性，并在 AST 层面新增了对应的节点类型（见 `DeclTC.h`、`StmtTC.h`、`ExprTC.h`）以及对已有节点的属性扩展。

clang 的静态检查工具（如 clang-tidy、clang-query）依赖 AST Matcher 框架来描述和匹配 AST 模式。目前框架中只有一个 TC Matcher（`isAsyncSpecified()`），无法覆盖 TC 新增的 AST 节点，需要系统地扩充。

**目标**：为所有 TC 新增/扩展的 AST 节点提供完整的 AST Matcher 支持，使 clang-tidy / clang-query 等工具能够识别和分析 TC 代码。

---

## 2. TC AST 节点梳理

### 2.1 新增 Decl 节点（`DeclTC.h`，`TCDeclNodes.td`）

| 节点类 | 说明 | 关键属性/方法 |
|--------|------|--------------|
| `TCMethodDecl` | 成员函数声明（extends `FunctionDecl`） | `getHasThisParam()`, `getExtendedType()`, `isDestructor()` |
| `TraitDecl` | `_Trait` 接口声明（extends `TagDecl`） | `fields()`, `getDefinition()`, `isTrait()` |
| `ImplTraitDecl` | `_Impl _Trait X for Type` 声明 | `getTraitDecl()` |
| `TraitTemplateDecl` | 泛型 `_Trait` 模板 | `getTemplatedDecl()`, `specializations()` |
| `TraitTemplateSpecializationDecl` | 泛型 `_Trait` 特化 | `getSpecializedTemplate()`, `getTemplateArgs()` |

### 2.2 新增 Stmt/Expr 节点（`StmtTC.h`、`ExprTC.h`，`TCStmtNodes.td`）

| 节点类 | 说明 | 关键属性/方法 |
|--------|------|--------------|
| `SafeStmt` | `_Safe ;` / `_Unsafe ;` 语句 | `getSafeZoneSpecifier()`, `getSubStmt()` |
| `AwaitExpr` | `_Await` 表达式（异步协程） | `getSubExpr()` |
| `SafeExpr` | Safe Zone 内的表达式 | `getSafeZoneSpecifier()`, `getSubExpr()` |

### 2.3 现有节点的 TC 属性扩展

| 位置 | 扩展属性/方法 | 说明 |
|------|--------------|------|
| `FunctionDecl` | `isAsyncSpecified()` | 是否为异步函数（已有 Matcher） |
| `FunctionDecl` | `getSafeZoneSpecifier()` → `SZ_None/SZ_Safe/SZ_Unsafe` | 函数的安全区说明符 |
| `QualType` | `isOwnedQualified()` | 是否带 `_Owned` 限定符 |
| `QualType` | `isBorrowQualified()` | 是否带 `_Borrow` 限定符 |
| `Type` | `isTraitType()` / `isTraitPointerType()` / `hasTraitType()` | 是否为 `_Trait` 类型/指针 |
| `Type` | `isTCTemplateRecordType()` | 是否为 TC 泛型 struct/union |
| `Type` | `isTCFutureType()` | 是否为协程 Future 类型 |
| `Type` | `hasOwnedFields()` / `hasBorrowFields()` | struct 是否含 owned/borrow 字段 |
| `RecordDecl` | `isTrait()` | `TagKind == TTK_Trait` |

### 2.4 TC 属性（`TCAttr.td`）

| 属性 | 说明 |
|------|------|
| `CountAttr` / `ReturnsCountAttr` | `__attribute__((count(...)))` 数组长度标注 |
| `CountIndexAttr` / `ReturnsCountIndexAttr` | 通过参数索引标注数组长度 |
| `ByteCountAttr` / `ReturnsByteCountAttr` | 字节数标注 |
| `ByteCountIndexAttr` / `ReturnsByteCountIndexAttr` | 通过参数索引标注字节数 |
| `FunctionLikeMacroAttr` | `__attribute__((function_like_macro))` |
| `OperatorAttr` | `__attribute__((operator Op))` 运算符重载 |

---

## 3. 需要修改的文件

| 文件 | 修改内容 |
|------|---------|
| `clang/include/clang/ASTMatchers/ASTMatchers.h` | 添加节点 Matcher 的 `extern` 声明 + narrow Matcher 实现 |
| `clang/lib/ASTMatchers/ASTMatchersInternal.cpp` | 添加节点 Matcher 的定义（`VariadicDynCastAllOfMatcher` 实例化） |
| `clang/lib/ASTMatchers/Dynamic/Registry.cpp` | 注册新 Matcher，使 clang-query 可以使用 |
| `clang/unittests/ASTMatchers/ASTMatchersNodeTest.cpp` | 添加节点 Matcher 单元测试 |
| `clang/unittests/ASTMatchers/ASTMatchersNarrowingTest.cpp` | 添加 narrow Matcher 单元测试 |

---

## 4. Matcher 设计清单

### 4.1 节点 Matcher（Node Matchers）

节点 Matcher 使用 `VariadicDynCastAllOfMatcher` 模式，用于匹配特定的 AST 节点类型。

#### 4.1.1 Decl 节点 Matcher

```cpp
// ASTMatchers.h（声明）
#if ENABLE_TC
/// Matches TC member function declarations.
///
/// Given
/// \code
///   void int::print(int* this) { ... }
/// \endcode
/// tcMethodDecl() will match the above member function.
extern const internal::VariadicDynCastAllOfMatcher<Decl, TCMethodDecl>
    tcMethodDecl;

/// Matches _Trait declarations.
///
/// Given
/// \code
///   _Trait Shape { int getArea(This* this); };
/// \endcode
/// traitDecl() will match _Trait Shape.
extern const internal::VariadicDynCastAllOfMatcher<Decl, TraitDecl>
    traitDecl;

/// Matches _Impl _Trait X for Type declarations.
///
/// Given
/// \code
///   _Impl _Trait Shape for struct Square;
/// \endcode
/// implTraitDecl() will match the above _Impl declaration.
extern const internal::VariadicDynCastAllOfMatcher<Decl, ImplTraitDecl>
    implTraitDecl;

/// Matches generic _Trait template declarations.
extern const internal::VariadicDynCastAllOfMatcher<Decl, TraitTemplateDecl>
    traitTemplateDecl;

/// Matches _Trait template specialization declarations.
extern const internal::VariadicDynCastAllOfMatcher<Decl,
                                                    TraitTemplateSpecializationDecl>
    traitTemplateSpecializationDecl;
#endif // ENABLE_TC
```

```cpp
// ASTMatchersInternal.cpp（定义）
#if ENABLE_TC
const internal::VariadicDynCastAllOfMatcher<Decl, TCMethodDecl> tcMethodDecl;
const internal::VariadicDynCastAllOfMatcher<Decl, TraitDecl> traitDecl;
const internal::VariadicDynCastAllOfMatcher<Decl, ImplTraitDecl> implTraitDecl;
const internal::VariadicDynCastAllOfMatcher<Decl, TraitTemplateDecl>
    traitTemplateDecl;
const internal::VariadicDynCastAllOfMatcher<Decl, TraitTemplateSpecializationDecl>
    traitTemplateSpecializationDecl;
#endif
```

#### 4.1.2 Stmt/Expr 节点 Matcher

```cpp
// ASTMatchers.h（声明）
#if ENABLE_TC
/// Matches _Safe / _Unsafe statements.
///
/// Given
/// \code
///   void f(void) { _Safe ; }
/// \endcode
/// safeStmt() will match the _Safe statement.
extern const internal::VariadicDynCastAllOfMatcher<Stmt, SafeStmt> safeStmt;

/// Matches _Await expressions in _Async functions.
///
/// Given
/// \code
///   _Async int foo(void); _Async void f(void) { _Await foo(); }
/// \endcode
/// awaitExpr() will match '_Await foo()'.
extern const internal::VariadicDynCastAllOfMatcher<Stmt, AwaitExpr> awaitExpr;

/// Matches safe-zone expressions (SafeExpr wrapper nodes).
extern const internal::VariadicDynCastAllOfMatcher<Stmt, SafeExpr> safeExpr;
#endif // ENABLE_TC
```

```cpp
// ASTMatchersInternal.cpp（定义）
#if ENABLE_TC
const internal::VariadicDynCastAllOfMatcher<Stmt, SafeStmt> safeStmt;
const internal::VariadicDynCastAllOfMatcher<Stmt, AwaitExpr> awaitExpr;
const internal::VariadicDynCastAllOfMatcher<Stmt, SafeExpr> safeExpr;
#endif
```

---

### 4.2 Narrow Matcher（属性过滤 Matcher）

Narrow Matcher 在已有节点 Matcher 的基础上，进一步过滤 TC 特有属性。

#### 4.2.1 TCMethodDecl 相关

```cpp
#if ENABLE_TC
/// Matches TC member functions that have a 'this' parameter (instance methods).
///
/// Given
/// \code
///   struct S {};
///   void struct S::foo(This* this) { }   // instance method — matches
///   void struct S::bar(void) { }          // static method — does not match
/// \endcode
AST_MATCHER(TCMethodDecl, hasThisParam) {
  return Node.getHasThisParam();
}

/// Matches TC member functions that are TC destructors (~TypeName(TypeName this)).
AST_MATCHER(TCMethodDecl, isTCDestructor) {
  return Node.isDestructor();
}

/// Matches TC member functions whose extended type satisfies InnerMatcher.
///
/// Given
/// \code
///   struct S {};
///   void struct S::foo(This* this) { }
/// \endcode
/// tcMethodDecl(hasExtendedType(hasDeclaration(recordDecl(hasName("S"))))) matches.
AST_MATCHER_P(TCMethodDecl, hasExtendedType,
              internal::Matcher<QualType>, InnerMatcher) {
  return InnerMatcher.matches(Node.getExtendedType(), Finder, Builder);
}
#endif
```

#### 4.2.2 _Trait / ImplTrait 相关

```cpp
#if ENABLE_TC
/// Matches _Trait declarations that have a complete definition.
AST_MATCHER(TraitDecl, isDefinition) {
  return Node.isThisDeclarationADefinition();
}

/// Matches ImplTraitDecl nodes whose associated TraitDecl satisfies InnerMatcher.
/// Note: getTraitDecl() is non-const, so const_cast is required.
AST_MATCHER_P(ImplTraitDecl, forTrait,
              internal::Matcher<TraitDecl>, InnerMatcher) {
  if (TraitDecl *TD = const_cast<ImplTraitDecl &>(Node).getTraitDecl())
    return InnerMatcher.matches(*TD, Finder, Builder);
  return false;
}
#endif
```

#### 4.2.3 SafeStmt / SafeExpr 相关（安全区匹配）

```cpp
#if ENABLE_TC
/// Matches _Safe statements (SafeStmt with SafeZoneSpecifier == SZ_Safe).
///
/// Given
/// \code
///   _Safe ;
/// \endcode
/// safeStmt(isSafeZone()) matches.
AST_MATCHER(SafeStmt, isSafeZone) {
  return Node.getSafeZoneSpecifier() == SZ_Safe;
}

/// Matches _Unsafe statements (SafeStmt with SafeZoneSpecifier == SZ_Unsafe).
AST_MATCHER(SafeStmt, isUnsafeZone) {
  return Node.getSafeZoneSpecifier() == SZ_Unsafe;
}

/// Matches functions declared in a safe zone.
AST_MATCHER(FunctionDecl, hasSafeZone) {
  return Node.getSafeZoneSpecifier() == SZ_Safe;
}

/// Matches functions declared in an unsafe zone.
AST_MATCHER(FunctionDecl, hasUnsafeZone) {
  return Node.getSafeZoneSpecifier() == SZ_Unsafe;
}
#endif
```

#### 4.2.4 所有权/借用类型限定符相关

> **注意**：`RecordDecl` 不继承 `ValueDecl`，没有 `getType()` 方法返回 record 自身的类型。
> `hasOwnedFields`/`hasBorrowFields` 须通过 `ASTContext::getRecordType()` 获取类型再查询。

```cpp
#if ENABLE_TC
/// Matches variable/field/parameter declarations whose type is _Owned-qualified.
AST_MATCHER(ValueDecl, hasOwnedType) {
  return Node.getType().isOwnedQualified();
}

/// Matches variable/field/parameter declarations whose type is _Borrow-qualified.
AST_MATCHER(ValueDecl, hasBorrowType) {
  return Node.getType().isBorrowQualified();
}

/// Matches struct/union declarations that contain at least one _Owned field.
AST_MATCHER(RecordDecl, hasOwnedFields) {
  const Type *T = Node.getASTContext().getRecordType(&Node).getTypePtrOrNull();
  return T && T->hasOwnedFields();
}

/// Matches struct/union declarations that contain at least one _Borrow field.
AST_MATCHER(RecordDecl, hasBorrowFields) {
  const Type *T = Node.getASTContext().getRecordType(&Node).getTypePtrOrNull();
  return T && T->hasBorrowFields();
}
#endif
```

#### 4.2.5 _Trait 类型相关

> **注意**：`QualType` 不是 AST Matcher 框架的可遍历节点，不能直接用 `AST_MATCHER(QualType, ...)`。
> 正确做法是在 `ValueDecl` 上检查其类型属性。

```cpp
#if ENABLE_TC
/// Matches TagDecl nodes that represent a _Trait (TTK_Trait).
///
/// Note: TC _Trait declarations produce TraitDecl (a TagDecl subclass),
/// NOT RecordDecl. Using RecordDecl would never match because no RecordDecl
/// has TTK_Trait — only TraitDecl does. TagDecl is the correct base type.
/// Usage: tagDecl(isTCTrait()) matches _Trait declarations.
AST_MATCHER(TagDecl, isTCTrait) {
  return Node.isTrait();
}

/// Matches value declarations whose type is a TC _Trait type or _Trait pointer.
AST_MATCHER(ValueDecl, hasTraitType) {
  return Node.getType()->isTraitType() || Node.getType()->isTraitPointerType();
}

/// Matches value declarations whose type is a pointer to a TC _Trait.
AST_MATCHER(ValueDecl, hasTraitPointerType) {
  return Node.getType()->isTraitPointerType();
}
#endif
```

#### 4.2.6 TC 泛型相关

> **注意**：`RecordDecl::getType()` 不存在（`RecordDecl` 继承自 `TagDecl -> TypeDecl`，
> 没有 `ValueDecl::getType()`）。正确做法是通过 `ASTContext::getRecordType()`。
> `getRecordType` 本就接受 `const RecordDecl *`，无需 `const_cast`。

```cpp
#if ENABLE_TC
/// Matches TC generic struct/union declarations (isTCTemplateRecordType).
AST_MATCHER(RecordDecl, isTCGenericRecord) {
  return Node.getASTContext().getRecordType(&Node)->isTCTemplateRecordType();
}
#endif
```

#### 4.2.7 运算符重载属性相关

```cpp
#if ENABLE_TC
/// Matches functions with the TC __attribute__((operator Op)) attribute.
AST_MATCHER(FunctionDecl, hasTCOperatorAttr) {
  return Node.hasAttr<OperatorAttr>();
}

/// Matches functions with the __attribute__((function_like_macro)) attribute.
AST_MATCHER(FunctionDecl, isFunctionLikeMacro) {
  return Node.hasAttr<FunctionLikeMacroAttr>();
}
#endif
```

---

### 4.3 Dynamic Registry 注册（`Registry.cpp`）

在 `Registry.cpp` 的 `RegisterMatchers` 函数中加入：

```cpp
#if ENABLE_TC
  // TC narrow matchers for existing nodes
  REGISTER_MATCHER(isAsyncSpecified);   // pre-existing matcher, register here
  // TC node matchers
  REGISTER_MATCHER(tcMethodDecl);
  REGISTER_MATCHER(traitDecl);
  REGISTER_MATCHER(implTraitDecl);
  REGISTER_MATCHER(traitTemplateDecl);
  REGISTER_MATCHER(traitTemplateSpecializationDecl);
  REGISTER_MATCHER(safeStmt);
  REGISTER_MATCHER(awaitExpr);
  REGISTER_MATCHER(safeExpr);
  // TC narrow matchers
  REGISTER_MATCHER(hasThisParam);
  REGISTER_MATCHER(isTCDestructor);
  REGISTER_MATCHER(hasExtendedType);
  REGISTER_MATCHER(forTrait);
  REGISTER_MATCHER(isSafeZone);
  REGISTER_MATCHER(isUnsafeZone);
  REGISTER_MATCHER(hasSafeZone);
  REGISTER_MATCHER(hasUnsafeZone);
  REGISTER_MATCHER(hasOwnedType);
  REGISTER_MATCHER(hasBorrowType);
  REGISTER_MATCHER(hasOwnedFields);
  REGISTER_MATCHER(hasBorrowFields);
  REGISTER_MATCHER(isTCTrait);
  REGISTER_MATCHER(hasTraitType);
  REGISTER_MATCHER(hasTraitPointerType);
  REGISTER_MATCHER(isTCGenericRecord);
  REGISTER_MATCHER(hasTCOperatorAttr);
  REGISTER_MATCHER(isFunctionLikeMacro);
#endif
```

---

## 5. 修改位置详细说明

### 5.1 `ASTMatchers.h`

- **引入头文件**（在 `#if ENABLE_TC` 块内）：
  ```cpp
  #include "clang/AST/TC/DeclTC.h"
  #include "clang/AST/TC/StmtTC.h"
  #include "clang/AST/TC/ExprTC.h"
  ```

- **`extern` 声明位置**（保持与现有代码风格一致）：
  - Decl 节点 Matcher 放在现有 `cxxMethodDecl` 附近（~第 1312 行），整体包在 `#if ENABLE_TC ... #endif`
  - Stmt/Expr 节点 Matcher 放在现有 `coawaitExpr` 附近（~第 2436 行），同样包在 `#if ENABLE_TC ... #endif`
  - Narrow Matcher 放在现有 `isAsyncSpecified()` 附近（~第 7751 行），扩展该 `#if ENABLE_TC` 块

### 5.2 `ASTMatchersInternal.cpp`

- 在现有 `cxxMethodDecl` / `cxxConversionDecl` 等定义之后（~第 799 行）添加 TC 节点定义：
  ```cpp
  #if ENABLE_TC
  const internal::VariadicDynCastAllOfMatcher<Decl, TCMethodDecl> tcMethodDecl;
  // ... 其余定义
  #endif
  ```

### 5.3 `Registry.cpp`

- 在 `REGISTER_MATCHER(cxxMethodDecl)` 附近（~第 198 行）添加所有 TC Matcher 的注册

---

## 6. 实现优先级

| 优先级 | Matcher 分组 | 原因 |
|--------|-------------|------|
| P0 | `tcMethodDecl` + `hasThisParam` + `hasExtendedType` | 成员函数是最常用的 TC 特性，静态检查工具的主要目标 |
| P0 | `hasOwnedType` + `hasBorrowType` | 所有权/借用是 TC 内存安全核心，对应现有 TCBorrowChecker / TCOwnership 分析 |
| P0 | `safeStmt` + `isSafeZone` + `isUnsafeZone` | Safe Zone 是内存安全边界，高优先级 |
| P1 | `traitDecl` + `implTraitDecl` + `isTCTrait` | _Trait 特性完整性支持 |
| P1 | `awaitExpr` + `isAsyncSpecified`（已有）+ `hasSafeZone` | 异步协程分析 |
| P2 | `traitTemplateDecl` + `traitTemplateSpecializationDecl` | 泛型 _Trait 支持 |
| P2 | `isTCGenericRecord` + `hasTCOperatorAttr` + `isFunctionLikeMacro` | 泛型和属性支持 |

---

## 7. 单元测试方案

测试文件位于 `clang/unittests/ASTMatchers/`，TC 相关测试用 `#if ENABLE_TC ... #endif` 包裹。

### 7.1 节点 Matcher 测试（`ASTMatchersNodeTest.cpp`）

```cpp
#if ENABLE_TC
TEST_P(ASTMatchersTest, TCMethodDecl) {
  // 使用 .tc 文件或 LangOptions 开启 TC 模式
  EXPECT_TRUE(matchesTC(
    "void int::foo(int* this) {}",
    tcMethodDecl(hasName("foo"))));
  EXPECT_FALSE(matchesTC(
    "void bar() {}",
    tcMethodDecl()));
}

TEST_P(ASTMatchersTest, TraitDecl) {
  EXPECT_TRUE(matchesTC(
    "_Trait Shape { int getArea(This* this); };",
    traitDecl(hasName("Shape"))));
}

TEST_P(ASTMatchersTest, SafeStmt) {
  EXPECT_TRUE(matchesTC(
    "void f(void) { _Safe ; }",
    safeStmt(isSafeZone())));
  EXPECT_TRUE(matchesTC(
    "void f(void) { _Unsafe ; }",
    safeStmt(isUnsafeZone())));
}

TEST_P(ASTMatchersTest, AwaitExpr) {
  EXPECT_TRUE(matchesTC(
    "_Async int g(void); _Async int f(void) { int x = _Await g(); return x; }",
    awaitExpr()));
}
#endif
```

### 7.2 Narrow Matcher 测试（`ASTMatchersNarrowingTest.cpp`）

```cpp
#if ENABLE_TC
TEST_P(ASTMatchersTest, HasThisParam) {
  EXPECT_TRUE(matchesTC(
    "void int::foo(int* this) {}",
    tcMethodDecl(hasThisParam())));
  EXPECT_FALSE(matchesTC(
    "void int::bar() {}",  // static member function
    tcMethodDecl(hasThisParam())));
}

TEST(TCNarrowMatcherTest, HasOwnedType) {
  EXPECT_TRUE(matchesTC(
    "void f(void) { int* _Owned p = (int* _Owned)nullptr; }",
    varDecl(hasOwnedType())));
  EXPECT_TRUE(notMatchesTC(
    "void f(void) { int* p = (int*)0; (void)p; }",
    varDecl(hasOwnedType())));
}

TEST(TCNarrowMatcherTest, HasBorrowType) {
  // Use function parameter to avoid _Mut borrow expressions outside _Safe.
  EXPECT_TRUE(matchesTC(
    "void f(int* _Borrow r) { (void)r; }",
    varDecl(hasBorrowType())));
  EXPECT_TRUE(notMatchesTC(
    "void f(int* r) { (void)r; }",
    varDecl(hasBorrowType())));
}
#endif
```

---

## 8. 与静态检查工具的集成示例

开发完成后，clang-tidy 检查器可以用以下方式使用新 Matcher：

### 检查器示例 1：检测在 unsafe 块中对 _Owned 指针的操作

```cpp
// 在 clang-tidy check 的 registerMatchers() 中：
Finder->addMatcher(
  varDecl(hasOwnedType(),
          hasAncestor(safeStmt(isUnsafeZone()))).bind("unsafe_owned"),
  this);
```

### 检查器示例 2：检测未通过 _Impl 声明就使用 _Trait 指针的情况

```cpp
Finder->addMatcher(
  varDecl(hasType(pointsTo(isTraitQualType())))
    .bind("trait_ptr"),
  this);
```

### 检查器示例 3：检测成员函数中 this 指针的非法使用

```cpp
Finder->addMatcher(
  tcMethodDecl(hasThisParam(),
                isDefinition()).bind("member_func"),
  this);
```

### 检查器示例 4：检测 await 在非 async 函数中使用

```cpp
Finder->addMatcher(
  awaitExpr(
    hasAncestor(functionDecl(unless(isAsyncSpecified())))).bind("bad_await"),
  this);
```

---

## 9. 注意事项

1. **编译条件**：所有 TC 代码必须包在 `#if ENABLE_TC ... #endif` 中，确保非 TC 构建不受影响。

2. **头文件包含**：`ASTMatchers.h` 需要在 TC 条件块内引入 `DeclTC.h`、`StmtTC.h`、`ExprTC.h`，避免在非 TC 构建中引入不必要依赖。

3. **`VariadicDynCastAllOfMatcher` vs `AST_MATCHER`**：
   - 节点类型 Matcher（如 `tcMethodDecl()`）使用 `VariadicDynCastAllOfMatcher`，运行时类型安全转型
   - 属性过滤 Matcher（如 `hasThisParam()`）使用 `AST_MATCHER` 宏

4. **`TraitDecl` 继承自 `TagDecl`**：`traitDecl()` 应当也能配合 `hasName()`、`isDefinition()` 等通用 Matcher 使用，无需额外处理。

5. **`TCMethodDecl` 继承自 `FunctionDecl`**：`tcMethodDecl()` 可以复用所有 `functionDecl()` 的 narrow Matcher（如 `hasName()`、`isDefinition()`、`isAsyncSpecified()` 等）。

6. **动态 Registry 的 TC 守卫**：`Registry.cpp` 中的 `REGISTER_MATCHER` 宏展开后会查找全局变量，需确保对应 `#if ENABLE_TC` 块在 `ASTMatchersInternal.cpp` 中已定义，否则会链接错误。

---

## 10. 已知覆盖空白与后续开发任务

当前 29 个 Matcher 覆盖了 TC 新增特性的所有语法入口，但以下场景的精细查询能力尚不完整，记录为后续开发任务。

### 10.1 泛型 struct 模板定义入口缺失

**现状**：`isTCGenericRecord()` 通过 `isa<ClassTemplateSpecializationDecl>(RD)` 判断实例化节点，无法匹配模板定义（`ClassTemplateDecl`）本身。

**影响**：无法通过 Matcher 查询"所有定义了 `_Owned` 字段的泛型 struct 模板"；查询模板定义级别的属性需要绕行使用通用 Matcher 或自定义 Visitor。

**实现方案**：

```cpp
#if ENABLE_TC
/// Matches RecordDecl nodes that are the pattern of a TC generic struct template.
/// Unlike isTCGenericRecord() which matches instantiations
/// (ClassTemplateSpecializationDecl, e.g. struct Foo<int>),
/// this matcher targets the template definition (e.g. struct Foo<T> {}).
AST_MATCHER(RecordDecl, isTCGenericTemplate) {
  // In Clang, getDescribedClassTemplate() returns non-null when the RecordDecl
  // is the underlying pattern of a ClassTemplateDecl.
  // Verify this API is available and correct in the TC fork before use.
  return Node.getDescribedClassTemplate() != nullptr;
}
#endif
```

**配套测试**：

```cpp
#if ENABLE_TC
TEST(TCNodeMatcherTest, IsTCGenericTemplate) {
  EXPECT_TRUE(matchesTC("struct Foo<T> {};",
                          recordDecl(isTCGenericTemplate())));
  EXPECT_TRUE(notMatchesTC("struct Bar {};",
                              recordDecl(isTCGenericTemplate())));
  // 实例化节点不应被匹配（区别于 isTCGenericRecord）
  EXPECT_TRUE(notMatchesTC("struct Foo<T> {}; void g(struct Foo<int>* p) { (void)p; }",
                              recordDecl(isTCGenericTemplate(),
                                         hasName("Foo"),
                                         unless(hasAncestor(functionDecl())))));
}
#endif
```

---

### 10.2 `awaitExpr` / `safeExpr` 子表达式窄化 Matcher

**现状**：`awaitExpr()` 和 `safeExpr()` 只有节点 Matcher，无法对内部被包裹的子表达式做属性过滤，需借助 `hasDescendant()` 等通用手段绕行。

**影响**：无法简洁描述"被 `_Await` 的表达式返回 `int*`"、"`_Safe(expr)` 包裹的表达式包含 `_Owned` 变量"等查询。

**实现方案**：

```cpp
#if ENABLE_TC
/// Matches AwaitExpr nodes whose operand satisfies InnerMatcher.
///
/// Given
/// \code
///   _Async int bar(void); _Async void f(void) { _Await bar(); }
/// \endcode
/// awaitExpr(hasAwaitOperand(callExpr())) matches '_Await bar()'.
AST_MATCHER_P(AwaitExpr, hasAwaitOperand,
              internal::Matcher<Expr>, InnerMatcher) {
  if (const Expr *Sub = Node.getSubExpr())
    return InnerMatcher.matches(*Sub, Finder, Builder);
  return false;
}

/// Matches SafeExpr nodes whose wrapped expression satisfies InnerMatcher.
AST_MATCHER_P(SafeExpr, hasSafeOperand,
              internal::Matcher<Expr>, InnerMatcher) {
  if (const Expr *Sub = Node.getSubExpr())
    return InnerMatcher.matches(*Sub, Finder, Builder);
  return false;
}
#endif
```

---

### 10.3 `this` 参数限定符细分 Matcher

**现状**：`hasThisParam()` 只检查成员函数是否具有 `this` 参数，无法区分 `this` 的类型限定符（裸指针 / `_Borrow` / 值语义析构）。

**影响**：无法用 Matcher 精确匹配 TC 析构函数（`~T(This this)`，值语义）与普通实例方法（`This* this`，指针语义），也无法进一步查询 `_Borrow this` 方法。

**实现方案**：

```cpp
#if ENABLE_TC
/// Matches TCMethodDecl nodes where the type of the 'this' parameter
/// satisfies InnerMatcher.
///
/// Given
/// \code
///   _Owned struct S { _Public: int x; ~S(This this) {} };
/// \endcode
/// tcMethodDecl(hasThisQualifier(unless(pointsTo(anything())))) matches ~S,
/// because 'This this' is a value type (not a pointer).
///
/// Note: assumes the 'this' parameter is getParamDecl(0). Verify with TC
/// implementation before use.
AST_MATCHER_P(TCMethodDecl, hasThisQualifier,
              internal::Matcher<QualType>, InnerMatcher) {
  if (!Node.getHasThisParam() || Node.getNumParams() == 0)
    return false;
  return InnerMatcher.matches(Node.getParamDecl(0)->getType(), Finder, Builder);
}
#endif
```

**用法示例**：

```cpp
// 匹配所有 _Borrow this 成员方法
tcMethodDecl(hasThisQualifier(isBorrowQualified()))

// 匹配所有值语义 this（析构函数，this 不是指针）
tcMethodDecl(isTCDestructor(),
              hasThisQualifier(unless(pointsTo(anything()))))
```

---

### 10.4 泛型 Trait 实现的模板参数过滤

**现状**：`forTrait(m)` 匹配 `ImplTraitDecl` 所实现的 `TraitDecl`，但当 Trait 携带模板参数时（如 `_Impl _Trait Shape<int> for S`），无法区分具体的模板参数。

**影响**：无法查询"实现了 `Shape<int>` 的所有 `_Impl` 声明"，只能匹配"实现了任意 `Shape<T>` 的 `_Impl`"。

**实现方案**：

```cpp
#if ENABLE_TC
/// Matches ImplTraitDecl nodes where the N-th template argument of the
/// implemented Trait specialization satisfies InnerMatcher.
/// Requires the implemented Trait to be a TraitTemplateSpecializationDecl.
///
/// Given
/// \code
///   _Trait Shape<T> {}; struct Circle {};
///   _Impl _Trait Shape<int> for Circle;
/// \endcode
/// implTraitDecl(hasTraitTemplateArg(0, refersToType(asString("int"))))
/// matches the above _Impl declaration.
AST_MATCHER_P2(ImplTraitDecl, hasTraitTemplateArg,
               unsigned, N,
               internal::Matcher<TemplateArgument>, InnerMatcher) {
  const auto *TTSD = dyn_cast_or_null<TraitTemplateSpecializationDecl>(
      const_cast<ImplTraitDecl &>(Node).getTraitDecl());
  if (!TTSD || N >= TTSD->getTemplateArgs().size())
    return false;
  return InnerMatcher.matches(TTSD->getTemplateArgs()[N], Finder, Builder);
}
#endif
```

---

### 10.5 优先级建议

| 优先级 | 任务 | 理由 |
|--------|------|------|
| P1 | `hasThisQualifier(m)`（10.3） | 所有权检查场景中析构函数识别的直接需求 |
| P1 | `isTCGenericTemplate()`（10.1） | 泛型 struct 模板定义级别的静态检查入口 |
| P2 | `hasAwaitOperand(m)` / `hasSafeOperand(m)`（10.2） | 异步安全场景精细化分析 |
| P2 | `hasTraitTemplateArg(N, m)`（10.4） | 泛型 Trait 实现的类型约束检查 |
