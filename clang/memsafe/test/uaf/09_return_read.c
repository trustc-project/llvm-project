// return 语句中的 UAF 读：解引用位于 ReturnStmt 内（getCompoundParent 的
// 特判包装），曾因锚点落在包装语句上被静默丢弃插桩 -> 应检出 use-after-free。
#include <stdlib.h>

int main(void)
{
    int *p = malloc(4), *q = p;
    free(p);
    return *q;   /* UAF read in return */
}
