// 普通函数返回指针：变量经调用初始化，解引用不应误报 uninit-pointer-use。
// 覆盖 声明带初始化 与 先声明后赋值 两种形式。
static int storage;
int *get_ptr(void) { return &storage; }

int main(void) {
    int *p = get_ptr();   /* 声明 + 调用初始化 */
    *p = 42;
    int *q;
    q = get_ptr();        /* 先声明后赋值 */
    *q = 1;
    return 0;
}
