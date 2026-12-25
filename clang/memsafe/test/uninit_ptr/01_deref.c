/* uninitialized pointer: dereferenced before any assignment */
int main(void)
{
    int *p;            /* uninitialized */
    *p = 1;            /* use of uninitialized pointer */
    return 0;
}
