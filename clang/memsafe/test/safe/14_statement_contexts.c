// 各类语句上下文中的访问：switch-case / goto 标签 / do-while / 逗号表达式 /
// for 循环头声明的下标变量。检查须落在合法位置（不引用未声明变量），
// return 中的读访问仍须被检查（见 uaf/09_return_read.c）。
#include <stdlib.h>

int main(void)
{
    int arr[3] = {1, 2, 0}, *p = arr, s = 0, i;
    for (i = 0; i < 3; i++) s += p[i];      /* 锚点 ForStmt，变量在外声明 */
    for (int j = 0; j < 3; j++) s += arr[j];/* j 在 for-init：跳过该点检查 */
    while (*p) p++;
    do s++; while (0);

    int a = 5, *q = &a;
    switch (a) { case 5: *q = 6; break; default: break; }
    goto lab;
lab: *q = 7;
    int b = (*q, 2);                        /* 逗号表达式 */

    return (s == 4 && *q == 7 && b == 2) ? 0 : 1;
}
