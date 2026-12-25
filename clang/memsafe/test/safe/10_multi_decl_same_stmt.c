// 同一 DeclStmt 中"声明指针 + 立即使用"：检查不得插到语句之前
//（否则引用尚未声明的变量，LocalDeclMap 断言崩溃），应插到语句之后。
// 覆盖 解引用 / 下标 / 箭头 三种访问形态。
// 注：`int *p, b=*p;`（p 无初始化器）仍会被 AFTER 检查正确报告 uninit，
// 但访问本身可能先崩（程序自身 UB），故不作为套件用例。
struct S { int f; };

int main(void)
{
    int a = 42;
    int *p = &a, b = *p;                  /* deref in same-stmt decl */
    int arr[3] = {1, 2, 3}, c = arr[1];   /* subscript in same-stmt decl */
    struct S s = {.f = 7};
    struct S *q = &s, d0;
    d0.f = q->f;                          /* arrow after same-stmt pointer decl */
    return (b == 42 && c == 2 && d0.f == 7) ? 0 : 1;
}
