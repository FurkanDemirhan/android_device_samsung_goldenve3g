#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifndef __NR_swapon
#define __NR_swapon 87
#endif

#define ZRAM_DISKSIZE_PATH "/sys/block/zram0/disksize"
#define ZRAM_DEV_PATH "/dev/block/zram0"
#define ZRAM_SIZE_BYTES (320ULL * 1024ULL * 1024ULL)
#define PAGE_SZ 4096U

int main(void) {
    int fd;
    char buf[64];
    ssize_t n;
    uint8_t page[PAGE_SZ];
    uint32_t *hdr;

    fd = open(ZRAM_DISKSIZE_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "zram_setup: open %s failed: %s\n",
                ZRAM_DISKSIZE_PATH, strerror(errno));
        return 0;
    }

    n = read(fd, buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        if (strtoull(buf, NULL, 10) == 0) {
            int len = snprintf(buf, sizeof(buf), "%llu",
                               (unsigned long long)ZRAM_SIZE_BYTES);
            if (write(fd, buf, (size_t)len) != len) {
                fprintf(stderr, "zram_setup: write disksize failed: %s\n",
                        strerror(errno));
                close(fd);
                return 1;
            }
        }
    }
    close(fd);

    fd = open(ZRAM_DEV_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "zram_setup: open %s failed: %s\n",
                ZRAM_DEV_PATH, strerror(errno));
        return 1;
    }

    memset(page, 0, sizeof(page));
    hdr = (uint32_t *)(page + 1024);
    hdr[0] = 1;
    hdr[1] = (uint32_t)(ZRAM_SIZE_BYTES / PAGE_SZ) - 1U;
    hdr[2] = 0;
    memcpy(page + PAGE_SZ - 10, "SWAPSPACE2", 10);

    if (write(fd, page, sizeof(page)) != (ssize_t)sizeof(page)) {
        fprintf(stderr, "zram_setup: mkswap write failed: %s\n",
                strerror(errno));
        close(fd);
        return 1;
    }
    close(fd);

    if (syscall(__NR_swapon, ZRAM_DEV_PATH, 0) != 0 && errno != EBUSY) {
        fprintf(stderr, "zram_setup: swapon failed: %s\n", strerror(errno));
        return 1;
    }

    return 0;
}
