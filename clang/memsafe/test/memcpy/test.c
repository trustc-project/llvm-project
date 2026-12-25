#include <string.h>

/* out-of-bounds: memcpy 16 bytes into an 8-byte buffer */
int main(void) {
    char small[8];
    size_t bytes = 16;
    memcpy(small, "0123456789abcdef", bytes);
    return small[0];
}
