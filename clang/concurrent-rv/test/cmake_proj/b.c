#include <stdio.h>

int shared_counter = 0;

int main(void) {
    printf("shared_counter = %d\n", shared_counter);
    return 0;
}
