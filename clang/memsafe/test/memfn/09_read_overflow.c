#include <unistd.h>
#include <fcntl.h>

/* out-of-bounds: read() fills 16 bytes into an 8-byte buffer */
int main(void)
{
    char dst[8];
    int fd = open("/dev/null", O_RDONLY);
    read(fd, dst, 16);
    return dst[0];
}
