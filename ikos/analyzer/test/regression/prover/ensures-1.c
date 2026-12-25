extern void __ikos_ensures_assert(int);
extern int __ikos_nondet_int(void);

int main() {
  int x = __ikos_nondet_int();
  if (x < -1 || x > 1) return 0;
  __ikos_ensures_assert(x >= -1);  // always holds
  __ikos_ensures_assert(x > 0);    // may not hold
  return 0;
}
