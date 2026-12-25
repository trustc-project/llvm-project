# TC Method CV-Qualified Extended Type 语言建议

日期：2026-07-08

## 背景

TC method declaration 中存在一类容易产生歧义的写法：

```c
void const int::foo(int *this);
char signed const int::f6();
```

当前 main 行为会优先把 `const` 作为外层返回类型 `DeclSpec` 的一部分处理。因此：

```c
char signed const int::f6()
```

会被理解为：

- 返回类型：`const signed char`
- extended type：`int`
- rewrite 结果：`const signed char int_f6(void)`

这也正是已有测试 `ambiguous_6.tc` 的预期。

## 建议

从语言直觉上，也可以考虑另一种规则：当 parser 已经看到 TC method 的 `::` 结构时，如果返回类型已经有类型说明符，则后续 `const/volatile/restrict` 可以归属到 TC extended type，而不是继续归到返回类型。

按这个建议：

```c
void const int::foo(int *this);
char signed const int::f6();
```

可理解为：

- `void const int::foo`：返回类型 `void`，extended type `const int`
- `char signed const int::f6`：返回类型 `signed char`，extended type `const int`

对应 rewrite 可能变为：

```c
void const_int_foo(int *this);
signed char const_int_f6(void);
```

## 风险

该建议会改变已有测试 `ambiguous_6.tc` 的语义归属：

```c
char signed const int::f6()
```

已有预期是：

```c
const signed char int_f6(void)
```

如果采用本建议，则会变为：

```c
signed char const_int_f6(void)
```

因此，这不是一个单纯 parser bugfix，而是语言规则调整。合入前需要明确：

1. TC 是否允许 cv-qualified extended type，例如 `const int`、`volatile struct S`。
2. 在 `char signed const int::f6()` 这类歧义写法中，`const` 应优先归属返回类型还是 extended type。
3. 是否需要给用户提供迁移说明或禁止歧义写法。

## 当前处理

当前修复选择尊重已有测试 `ambiguous_6.tc`，撤回会改变其行为的 parser 修改。

此前新增的两个测试：

- `int_cv_qualified_extended_type.tc`
- `struct_cv_qualified_extended_type.tc`

属于上述语言建议的验证用例，不应作为当前 main 语义下的正式测试保留，因此已删除。若后续语言规则确认采用本建议，可以重新添加对应 parser/Sema 实现和测试。
