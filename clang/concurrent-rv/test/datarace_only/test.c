/* Standalone -frv-datarace test (no .mop): two threads write a shared global
 * without any synchronization -> a write/write data race the built-in RaceHB
 * detector must flag. */
#include <pthread.h>

int shared = 0;

void *writer(void *arg) {
    shared = 42;
    return 0;
}

int main(void) {
    pthread_t t1, t2;
    pthread_create(&t1, 0, writer, 0);
    pthread_create(&t2, 0, writer, 0);
    pthread_join(t1, 0);
    pthread_join(t2, 0);
    return 0;
}
