# TC 风格检查规则（clang-tidy 可实现）

> 基于 TC（毕昇 C）新增语言特性整理，聚焦可通过 AST Matcher 实现为 clang-tidy checker 的风格检查规则。已排除 TC Sema 在编译阶段拦截的规则（Sema 报 error 则 clang-tidy checker 冗余）。

---

## 规则总览

| 编号 | 规则名称 | 分类 | 实现方式 | Sema 验证 |
|------|---------|------|----------|:---:|
| BW-01 | 禁止多级 _Borrow | 借用 | Matcher + checker 逻辑 | 不拦截 |
| SZ-01 | _Safe 函数参数和返回值必须是安全类型 | 安全区 | Matcher + checker 逻辑 | 不拦截 |
| SZ-02 | _Safe 内变量声明必须初始化 | 安全区 | 纯 Matcher | 不拦截 |
| SZ-03 | _Safe 内禁止 goto/label 跳转语句 | 安全区 | 纯 Matcher | 不拦截 |
| SZ-04 | _Safe 内禁止 ++/-- 运算符 | 安全区 | 纯 Matcher | 不拦截 |
| SZ-05 | _Safe 内禁止修改全局变量 | 安全区 | Matcher + checker 逻辑 | 不拦截 |
| AS-01 | _Async 函数调用应使用 _Await | 异步 | 纯 Matcher | 不拦截 |
| MF-01 | 禁止为 cv-qualified 类型添加成员函数 | 成员函数 | 纯 Matcher | 不拦截 |
| MF-02 | 实例成员函数的 `this` 参数必须命名为 `this` | 成员函数 | 纯 Matcher | — |
| MF-03 | 不建议为基础类型扩展公共成员函数 | 成员函数 | Matcher + checker 逻辑 | — |
| MF-04 | 禁止为指针类型扩展成员函数 | 成员函数 | 纯 Matcher | 不拦截 |
| TR-01 | _Trait 方法数量不宜过多（建议 ≤5） | _Trait | Matcher + checker 逻辑 | — |
| GL-01 | 泛型 struct 的类型参数命名建议 | 泛型 | Matcher + checker 逻辑 | — |
| SZ-06 | _Safe 内不建议声明 `volatile` 变量 | 安全区 | 纯 Matcher | 不拦截 |
| SZ-07 | 较大的 `_Unsafe` 块应提取为独立函数 | 安全区 | Matcher + checker 逻辑 | — |
| SZ-08 | _Safe 函数不建议使用递归 | 安全区 | Matcher + checker 逻辑 | 不拦截 |
| AS-02 | _Await 表达式的结果不应被丢弃 | 异步 | 纯 Matcher | — |

---

## 一、借用规则 (Borrow)

### BW-01：禁止多级 _Borrow

**规则描述**：不允许对借用类型再取借用，即 `int* _Borrow* _Borrow` 是非法的。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `varDecl(hasBorrowType())` | Narrow（新增） | 匹配 `_Borrow` 修饰的变量 |
| `hasType(pointerType())` | Narrow（clang 通用） | 匹配指针类型变量 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `VarDecl` | 变量声明，`getType()` 获取类型 |
| `QualType` | TC 扩展：`isBorrowQualified()`，需递归检查 pointee |

**Matcher 组合示例**：

```cpp
// 定位所有 _Borrow 指针变量
varDecl(hasBorrowType(), hasType(pointerType())).bind("borrow_ptr");
```

**实现注意事项**：纯 matcher 无法递归检查 pointee 类型是否也为 `_Borrow`。需在 checker 回调中从变量的 `QualType` 出发：取 `getTypePtr()->getPointeeType()`，对其调用 `isBorrowQualified()`，若为 true 则报错。需递归至最终 pointee 为止。

---

## 二、安全区规则 (Safe Zone)

### SZ-01：_Safe 函数参数和返回值必须是安全类型

**规则描述**：`_Safe` 修饰的函数的参数类型和返回值类型必须全部是安全类型（不得包含裸指针、union 等不安全类型）。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `functionDecl(hasSafeZone())` | Narrow（新增） | 匹配 `_Safe` 声明的函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `FunctionDecl` | TC 扩展：`getSafeZoneSpecifier()` 返回 `SZ_Safe` |
| `ParmVarDecl` | 参数声明节点，`getType()` 获取参数类型 |
| `QualType` | TC 扩展：`isOwnedQualified()` / `isBorrowQualified()` |

**Matcher 组合示例**：

```cpp
// 定位所有 _Safe 函数
functionDecl(hasSafeZone()).bind("safe_func");
```

**实现注意事项**："安全类型"是递归定义的——裸指针和 union 为不安全，包含不安全成员的 struct 也为不安全。纯 matcher 无法表达此递归逻辑。matcher 定位 `_Safe` 函数后，checker 回调中遍历所有参数类型和返回类型，递归判断。`_Owned` 指针和 `_Borrow` 指针是安全的；裸指针（`QualType::isPointerType()` 且 `!isOwnedQualified()` 且 `!isBorrowQualified()`）是不安全的。

---

### SZ-02：_Safe 内变量声明必须初始化

**规则描述**：在安全上下文（`_Safe` 函数体或 `_Safe { }` 语句块）内，变量声明时必须初始化。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `varDecl(unless(hasInitializer(anything())))` | Narrow（clang 通用） | 无初始化器的变量 |
| `safeStmt(isSafeZone())` | Node + Narrow（新增） | 匹配 `_Safe { }` 语句块 |
| `functionDecl(hasSafeZone())` | Narrow（新增） | 匹配 `_Safe` 函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `VarDecl` | 变量声明，`hasInit()` 判断是否有初始化 |
| `SafeStmt` | TC 新增：`_Safe { }` 语句节点 |
| `FunctionDecl` | TC 扩展：`getSafeZoneSpecifier()` |

**Matcher 组合示例**：

```cpp
// _Safe { } 语句块内未初始化变量
varDecl(unless(hasInitializer(anything())),
        hasAncestor(safeStmt(isSafeZone()))).bind("uninit_var");

// _Safe 函数体内未初始化变量
varDecl(unless(hasInitializer(anything())),
        hasAncestor(functionDecl(hasSafeZone())),
        unless(hasAncestor(safeStmt(isUnsafeZone())))).bind("uninit_var");
```

**实现注意事项**：
1. 安全上下文有两种形式——`_Safe { }` 语句块和 `_Safe void f(void)` 函数声明。前者用 `hasAncestor(safeStmt(isSafeZone()))`，后者用 `hasAncestor(functionDecl(hasSafeZone()))`。两者都必须覆盖。
2. `_Safe` 函数体内嵌套 `_Unsafe { }` 语句块时，内部变量不受"必须初始化"约束，需用 `unless(hasAncestor(safeStmt(isUnsafeZone())))` 排除。
3. 函数参数本身就是"由调用者初始化"的，不应被此规则检查。

---

### SZ-03：_Safe 内禁止 goto/label 跳转语句

**规则描述**：安全上下文内禁止 `goto` 和 `label:`。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `gotoStmt()` | Node（clang 通用） | 匹配 `goto label` |
| `labelStmt()` | Node（clang 通用） | 匹配 `label:` |
| `safeStmt(isSafeZone())` | Node + Narrow（新增） | 匹配 `_Safe { }` 语句块 |
| `functionDecl(hasSafeZone())` | Narrow（新增） | 匹配 `_Safe` 函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `GotoStmt` | clang 通用 |
| `LabelStmt` | clang 通用 |
| `SafeStmt` | TC 新增 |

**Matcher 组合示例**：

```cpp
// _Safe { } 内
gotoStmt(hasAncestor(safeStmt(isSafeZone()))).bind("safe_goto");
labelStmt(hasAncestor(safeStmt(isSafeZone()))).bind("safe_label");

// _Safe 函数体内（排除 _Unsafe 子块）
gotoStmt(hasAncestor(functionDecl(hasSafeZone())),
         unless(hasAncestor(safeStmt(isUnsafeZone())))).bind("safe_goto");
labelStmt(hasAncestor(functionDecl(hasSafeZone())),
          unless(hasAncestor(safeStmt(isUnsafeZone())))).bind("safe_label");
```

**实现注意事项**：`_Safe` 函数体内的嵌套 `_Unsafe { }` 块中 goto/label 是合法的，需排除。

---

### SZ-04：_Safe 内禁止 ++/-- 运算符

**规则描述**：安全上下文内禁止自增（`++`）和自减（`--`）运算符。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `unaryOperator(hasOperatorName("++"))` | Node + Narrow（clang） | 匹配 `++` |
| `unaryOperator(hasOperatorName("--"))` | Node + Narrow（clang） | 匹配 `--` |
| `safeStmt(isSafeZone())` | Node + Narrow（新增） | 匹配 `_Safe { }` |
| `functionDecl(hasSafeZone())` | Narrow（新增） | 匹配 `_Safe` 函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `UnaryOperator` | clang 通用一元运算符 |
| `SafeStmt` | TC 新增 |

**Matcher 组合示例**：

```cpp
unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")),
              hasAncestor(functionDecl(hasSafeZone())),
              unless(hasAncestor(safeStmt(isUnsafeZone()))))
  .bind("safe_incdec");

unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")),
              hasAncestor(safeStmt(isSafeZone())))
  .bind("safe_incdec");
```

---

### SZ-05：_Safe 内禁止修改全局变量

**规则描述**：安全上下文内禁止修改全局变量，仅允许读取。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `binaryOperator(isAssignmentOperator())` | Node + Narrow（clang） | 匹配赋值操作 |
| `unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")))` | Node + Narrow（clang） | 匹配自增自减 |
| `declRefExpr(to(varDecl(hasGlobalStorage())))` | Node + Narrow（clang） | 引用全局变量 |
| `safeStmt(isSafeZone())` | Node + Narrow（新增） | 匹配 `_Safe { }` |
| `functionDecl(hasSafeZone())` | Narrow（新增） | 匹配 `_Safe` 函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `BinaryOperator` | clang 通用赋值：`=`、`+=`、`-=` 等 |
| `UnaryOperator` | clang 通用自增自减 |
| `DeclRefExpr` | 变量引用，`getDecl()->hasGlobalStorage()` 判断全局 |
| `SafeStmt` | TC 新增 |

**Matcher 组合示例**：

```cpp
// 直接赋值给全局变量
binaryOperator(isAssignmentOperator(),
  hasLHS(declRefExpr(to(varDecl(hasGlobalStorage())))),
  hasAncestor(functionDecl(hasSafeZone())),
  unless(hasAncestor(safeStmt(isUnsafeZone())))
).bind("safe_mutate_global");

// 自增自减全局变量
unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")),
  hasUnaryOperand(declRefExpr(to(varDecl(hasGlobalStorage())))),
  hasAncestor(functionDecl(hasSafeZone())),
  unless(hasAncestor(safeStmt(isUnsafeZone())))
).bind("safe_mutate_global");
```

**实现注意事项**：仅覆盖直接赋值和自增自减。通过指针间接修改（`*global_ptr = val`）需要数据流分析，不在本 checker 范围内。

---

## 三、异步规则 (Async)

### AS-01：_Async 函数调用应使用 _Await

**规则描述**：调用 `_Async` 函数时，建议使用 `_Await` 等待其结果（warning 级别）。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `callExpr(callee(functionDecl(isAsyncSpecified())))` | Node + Narrow（新增） | 对 `_Async` 函数的调用 |
| `unless(hasAncestor(awaitExpr()))` | Narrow（clang 通用） | 未被 `_Await` 包裹 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `CallExpr` | 函数调用表达式 |
| `AwaitExpr` | TC 新增 |

**Matcher 组合示例**：

```cpp
callExpr(
  callee(functionDecl(isAsyncSpecified())),
  unless(hasAncestor(awaitExpr()))
).bind("async_call_without_await");
```

**实现注意事项**：此规则为风格建议，非强制错误，建议设 warning 级别。

---

## 四、成员函数规则 (Member Function)

### MF-01：禁止为 cv-qualified 类型添加成员函数

**规则描述**：禁止为 `const`、`volatile` 等 cv 限定类型扩展成员函数。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `tcMethodDecl()` | Node（新增） | 匹配 TC 成员函数声明 |
| `hasExtendedType(...)` | Narrow（新增） | 获取扩展目标类型（`QualType`） |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `TCMethodDecl` | TC 新增：`getExtendedType()` |
| `QualType` | clang 通用：`isConstQualified()` / `isVolatileQualified()` |

**Matcher 组合示例**：

```cpp
tcMethodDecl(
  hasExtendedType(isConstQualified())
).bind("method_on_const");

tcMethodDecl(
  hasExtendedType(isVolatileQualified())
).bind("method_on_volatile");
```

---

## 六、成员函数补充规则 (Member Function)

### MF-02：实例成员函数的 `this` 参数必须命名为 `this`

**规则描述**：TC 实例成员函数（第一个参数带 `this` 语义）的第一个形参应统一命名为 `this`，保持代码风格一致。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `tcMethodDecl(hasThisParam())` | Node + Narrow（新增） | 匹配有 `this` 参数的 TC 成员函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `TCMethodDecl` | TC 新增：`getHasThisParam()` |
| `ParmVarDecl` | 第一个参数，`getName()` 获取参数名 |

**Matcher 组合示例**：

```cpp
// 匹配有 this 参数的 TC 成员函数，在 checker 回调中检查第一个参数名
tcMethodDecl(hasThisParam()).bind("instance_method");
```

**实现注意事项**：在 checker 回调中获取第一个 `ParmVarDecl`，检查其名称是否为 `"this"`。`TCMethodDecl::param_begin()` 返回参数列表起始迭代器。

---

### MF-03：不建议为基础类型扩展公共成员函数

**规则描述**：对 `int`、`float`、`char` 等基础类型扩展成员函数是 TC 的特性之一，但过多扩展基础类型的成员函数会影响代码可读性。建议将通用工具函数封装为普通全局函数或在 `_Trait` 中定义。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `tcMethodDecl(hasExtendedType(qualType(isBuiltinType())))` | Node + Narrow | 扩展基础类型的 TC 方法 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `TCMethodDecl` | TC 新增：`getExtendedType()` |
| `BuiltinType` | clang 通用：`isBuiltinType()` 匹配 `int`/`char` 等 |

**Matcher 组合示例**：

```cpp
// 扩展基础类型的 TC 成员函数
tcMethodDecl(hasExtendedType(qualType(isBuiltinType()))).bind("builtin_method");
```

**实现注意事项**：此规则为风格建议（warning 级别）。在 checker 回调中统计同一基础类型上扩展的成员函数数量，超过一定阈值时发出提醒。

---

### MF-04：禁止为指针类型扩展成员函数

**规则描述**：TC 成员函数不允许扩展指针类型。如 `void int*::method(int* this)` 是非法的——成员函数应扩展值类型，而非指针类型。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `tcMethodDecl(hasExtendedType(qualType(pointerType())))` | Node + Narrow | 扩展指针类型的 TC 方法 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `TCMethodDecl` | TC 新增：`getExtendedType()` |
| `QualType` | clang 通用：`isPointerType()` |

**Matcher 组合示例**：

```cpp
tcMethodDecl(
  hasExtendedType(qualType(pointerType()))
).bind("method_on_ptr");
```

## 七、_Trait 规则 (Trait)

### TR-01：_Trait 方法数量不宜过多

**规则描述**：_Trait 中声明的方法应保持精简。如果 _Trait 中的方法数量过多（建议不超过 5 个），可能表明接口违反了单一职责原则——应考虑拆分为多个更聚焦的 _Trait。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `traitDecl()` | Node（新增） | 匹配 _Trait 声明 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `TraitDecl` | TC 新增：`fields()` 获取所有声明方法的迭代器 |

**Matcher 组合示例**：

```cpp
traitDecl().bind("trait");
```

**实现注意事项**：在 checker 回调中通过 `TraitDecl::field_begin()` / `field_end()` 遍历方法声明并计数。超过阈值时发出风格提醒。

---

## 八、泛型规则 (Generic)

### GL-01：泛型 struct 的类型参数命名建议

**规则描述**：泛型 struct（如 `struct Vec<T>`）的类型模板参数 `T` 建议使用有意义的名称（如 `ElementType`），单个大写字母仅在泛型逻辑非常简单（如容器类）时使用。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `isTCGenericRecord()` | Narrow（新增） | 匹配泛型 struct 的实例化 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `ClassTemplateSpecializationDecl` | 泛型 struct 实例化节点，`getTemplateArgs()` 获取模板参数 |

**Matcher 组合示例**：

```cpp
recordDecl(isTCGenericRecord()).bind("generic_record");
```

**实现注意事项**：在 checker 回调中通过 `ClassTemplateSpecializationDecl::getTemplateInstantiationArgs()` 获取模板参数，检查参数名长度。风格建议，设为 warning 级别。

---

## 九、安全区补充规则 (Safe Zone)

### SZ-06：_Safe 内不建议声明 `volatile` 变量

**规则描述**：`volatile` 通常用于硬件寄存器交互或信号处理，属于非安全操作范畴。在安全上下文中声明 `volatile` 局部变量通常是异常情况，建议添加注释说明原因。如果频繁使用，建议将相关操作封装到 `_Unsafe` 函数中。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `varDecl(hasType(isVolatileQualified()))` | Narrow（clang 通用） | 匹配 volatile 变量 |
| `safeStmt(isSafeZone())` | Node + Narrow（新增） | _Safe 区块 |
| `functionDecl(hasSafeZone())` | Narrow（新增） | _Safe 函数 |

**Matcher 组合示例**：

```cpp
// _Safe { } 内 volatile 变量
varDecl(
  hasType(isVolatileQualified()),
  hasAncestor(safeStmt(isSafeZone()))
).bind("safe_volatile");

// _Safe 函数体内 volatile 变量
varDecl(
  hasType(isVolatileQualified()),
  hasAncestor(functionDecl(hasSafeZone())),
  unless(hasAncestor(safeStmt(isUnsafeZone())))
).bind("safe_volatile");
```

---

### SZ-07：较大的 `_Unsafe` 块应提取为独立函数

**规则描述**：`_Safe` 函数中嵌入的 `_Unsafe` 代码块应尽量小，只包裹必要的不安全操作。如果 `_Unsafe` 块中的语句较多，建议将其提取为独立的 `_Unsafe` 函数，保持安全代码和非安全代码的清晰边界。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `safeStmt(isUnsafeZone())` | Node + Narrow（新增） | _Unsafe 代码块 |
| `compoundStmt()` | Node（clang 通用） | 代码块体 |

**Matcher 组合示例**：

```cpp
safeStmt(isUnsafeZone(),
  hasAncestor(functionDecl(hasSafeZone()))
).bind("large_unsafe_block");
```

**实现注意事项**：在 checker 回调中检查 `_Unsafe` 块的 `CompoundStmt` 的子语句数量，超过阈值（如 3 条）时提醒。

---

### SZ-08：_Safe 函数不建议使用递归

**规则描述**：安全区鼓励使用可预测、资源消耗可控的编程方式。递归调用可能导致栈溢出，且递归深度难以在编译期预估。在 `_Safe` 函数中建议使用迭代替代递归。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `functionDecl(hasSafeZone())` | Narrow（新增） | 匹配 `_Safe` 函数 |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `FunctionDecl` | TC 扩展：`getSafeZoneSpecifier()` |

**Matcher 组合示例**：

```cpp
functionDecl(hasSafeZone()).bind("safe_func");
```

**实现注意事项**：在 checker 回调中通过 `RecursiveASTVisitor` 检查函数体内是否存在对自身的调用（直接递归）。间接递归（A→B→A）的检测需要调用图分析，不在本 checker 范围内。

---

## 十、异步补充规则 (Async)

### AS-02：_Await 表达式的结果不应被丢弃

**规则描述**：`_Await` 用于等待异步操作的结果。如果 `_Await` 表达式的返回值未被使用（直接作为独立语句执行），可能是误用——开发者可能误以为仅在表达式中写 `_Await f()` 就会触发等待，但实际等待结果被丢弃了。

**涉及的 AST Matcher**：

| Matcher | 类型 | 说明 |
|---------|------|------|
| `awaitExpr()` | Node（新增） | 匹配 `_Await expr` |

**涉及的 AST 节点**：

| 节点 | 说明 |
|------|------|
| `AwaitExpr` | TC 新增：`getExpr()` 获取被等待的表达式 |

**Matcher 组合示例**：

```cpp
// _Await 作为独立语句（结果被丢弃）
awaitExpr(
  hasParent(exprWithCleanups(
    hasParent(compoundStmt())
  ))
).bind("discarded_await");
```

**实现注意事项**：当 `_Await` 表达式的结果被用在赋值语句右侧、函数参数、或作为 return 表达式时，表示结果被使用，不应告警。仅当 `_Await` 独立成句（作为 ExpressionStatement）时才告警。

---

## 附录：实现所需的 Matcher 注册清单

### 节点 Matcher

| Matcher | 对应 AST 节点 |
|---------|-------------|
| `tcMethodDecl` | `TCMethodDecl` |
| `traitDecl` | `TraitDecl` |
| `implTraitDecl` | `ImplTraitDecl` |
| `safeStmt` | `SafeStmt` |
| `awaitExpr` | `AwaitExpr` |
| `safeExpr` | `SafeExpr` |

### 窄化 Matcher

| Matcher | 作用域 | 描述 |
|---------|-------|------|
| `isAsyncSpecified` | `FunctionDecl` | 函数是否 `_Async` |
| `hasSafeZone` | `FunctionDecl` | 函数是否 `_Safe` |
| `hasUnsafeZone` | `FunctionDecl` | 函数是否 `_Unsafe` |
| `hasThisParam` | `TCMethodDecl` | 是否有 `this` 参数 |
| `isTCDestructor` | `TCMethodDecl` | 是否 TC 析构函数 |
| `hasExtendedType(m)` | `TCMethodDecl` | 扩展的目标类型 |
| `forTrait(m)` | `ImplTraitDecl` | 关联的 `_Trait` |
| `isTCTrait` | `TagDecl` | 是否 `_Trait` |
| `isSafeZone` | `SafeStmt` | 是否 `_Safe` 区 |
| `isUnsafeZone` | `SafeStmt` | 是否 `_Unsafe` 区 |
| `hasOwnedType` | `ValueDecl` | 类型是否 `_Owned` |
| `hasBorrowType` | `ValueDecl` | 类型是否 `_Borrow` |
| `hasOwnedFields` | `RecordDecl` | 是否含 `_Owned` 字段 |
| `hasBorrowFields` | `RecordDecl` | 是否含 `_Borrow` 字段 |
| `hasTCOperatorAttr` | `FunctionDecl` | 是否有 `operator` 属性 |
