/* out-of-bounds: stack (local) array overrun */
int main(void)
{
    int a[4];
    a[10] = 1;         /* out-of-bounds write */
    return 0;
}
