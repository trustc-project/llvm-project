#include <pthread.h>
#include <stdio.h>

int shared_value = 0;

void *writer_one(void *unused) {
  (void)unused;
  shared_value = 1;
  return NULL;
}

void *writer_two(void *unused) {
  (void)unused;
  shared_value = 2;
  return NULL;
}

int main(void) {
  pthread_t first;
  pthread_t second;

  // Two threads write the same global object without synchronization.
  pthread_create(&first, NULL, writer_one, NULL);
  pthread_create(&second, NULL, writer_two, NULL);
  pthread_join(first, NULL);
  pthread_join(second, NULL);

  printf("Shared value = %d\n", shared_value);
  return 0;
}
