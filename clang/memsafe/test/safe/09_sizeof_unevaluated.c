// sizeof/alignof 内的表达式永不求值：不得对其插桩（曾致 codegen
// "should not emit an unevaluated operand" 断言崩溃，assert() 宏展开含
// sizeof((expr)?1:0)，真实 TC 代码即由此触发）。
#include <stdlib.h>
#include <assert.h>

int main(void)
{
    int *p = malloc(sizeof(int));
    *p = 7;
    size_t s1 = sizeof(*p);              /* unevaluated deref */
    size_t s2 = sizeof(p[0]);            /* unevaluated subscript */
    size_t s3 = sizeof(p = (int*)0);     /* unevaluated assignment */
    (void)s1; (void)s2; (void)s3;
    assert(*p == 7);                     /* assert 宏的 sizeof 拷贝 */
    free(p);
    return 0;
}
