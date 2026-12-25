// 短路惯用法与含副作用表达式的组合：插桩不得改变求值条件与求值次数。
// - p && *p / p ? *p : 0 / while (s && s[1])：短路路径不插桩
// - *p++ / a[i++] / malloc(n++)：副作用表达式仅求值一次
#include <stdlib.h>

int main(void)
{
    int d = 7, *q = &d, *p = 0, r = 0;
    if (p && *p) r = 1;                 /* p=NULL：短路，不得误报 */
    if (p ? *p : 0) r = 2;              /* ?: 分支同理 */
    r += (q && *q);                     /* 左侧与正常路径仍受检查 */
    char buf[4] = "ab", *s = buf;
    int n = 0;
    while (*s && s[1]) { s++; n++; }    /* 惯用字符串扫描 */

    int arr[4] = {10, 20, 30, 40};
    int *e = arr;
    int v = *e++;                       /* ++ 仅一次：v==10 */
    int w = *e++;                       /* w==20 */
    int i = 0;
    int x = arr[i++];                   /* i 仅加一次 */
    int y = arr[i++];

    int m = 4;
    int *mp = (int*)malloc(m++);        /* m++ 仅一次 */
    int *mq = (int*)malloc(m++);        /* m==6，且 free 不误报 invalid-free */
    free(mp);
    free(mq);

    return (r == 1 && n == 1 && v == 10 && w == 20
            && x == 10 && y == 20 && i == 2 && m == 6) ? 0 : 1;
}
